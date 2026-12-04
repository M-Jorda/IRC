#!/usr/bin/env python3
"""Tests de bout en bout de ircserv : le vrai binaire, de vrais sockets TCP.

Usage :
    python3 tests/e2e/e2e.py [--valgrind] [--verbose] <chemin/vers/ircserv>

Le script lance le serveur lui-même sur un port libre, joue des scénarios avec
plusieurs clients, puis l'arrête avec SIGINT (comme un Ctrl+C).
Avec --valgrind, le serveur tourne sous valgrind et le script vérifie à la fin :
aucune erreur mémoire, aucune fuite, aucun fd resté ouvert.

Seulement la bibliothèque standard de Python (3.8 et plus) : rien à installer.
Code de sortie : 0 si tout passe, 1 sinon.
"""

import os
import re
import resource
import select
import signal
import socket
import subprocess
import sys
import tempfile
import time

PASSWORD = "pw42"
HOST = "127.0.0.1"

# Sous valgrind, le serveur est 20 à 50 fois plus lent : on attend plus longtemps.
TIMEOUT = 2.0
VERBOSE = False

_passed = 0
_failed = []


def check(cond, label):
    global _passed
    if cond:
        _passed += 1
        if VERBOSE:
            print("    ok  " + label)
    else:
        _failed.append(label)
        print("    KO  " + label)
    return cond


def free_port():
    s = socket.socket()
    s.bind((HOST, 0))
    port = s.getsockname()[1]
    s.close()
    return port


# ---------------------------------------------------------------------------
# Un client IRC minimal
# ---------------------------------------------------------------------------

class Client:
    def __init__(self, port, small_buffers=False):
        """small_buffers : petits buffers TCP des deux côtés, pour un client qui ne lit pas.
        Le serveur garde alors très vite dans son propre buffer ce qu'il veut lui envoyer."""
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        if small_buffers:
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 2048)
            # Petits segments : sur 127.0.0.1 ils font 64 Ko, et le noyau donne alors au
            # serveur un buffer d'envoi de plus d'un Mo.
            self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_MAXSEG, 536)
        self.sock.settimeout(TIMEOUT)
        self.sock.connect((HOST, port))
        self.buf = b""
        self.closed = False

    def send(self, text):
        """Envoie le texte tel quel (sans ajouter \\r\\n) : sert aux paquets partiels."""
        data = text if isinstance(text, bytes) else text.encode()
        self.sock.sendall(data)

    def line(self, text):
        self.send(text + "\r\n")

    def _fill(self, deadline):
        wait = max(0.0, deadline - time.time())
        ready, _, _ = select.select([self.sock], [], [], wait)
        if not ready:
            return
        try:
            data = self.sock.recv(65536)
        except OSError:
            data = b""
        if not data:
            self.closed = True
        self.buf += data

    def _next_line(self):
        if b"\r\n" not in self.buf:
            return None
        raw, self.buf = self.buf.split(b"\r\n", 1)
        return raw.decode(errors="replace")

    def expect(self, pattern, timeout=None):
        """Lit jusqu'à une ligne qui correspond à pattern (regex). La renvoie, ou None."""
        deadline = time.time() + (timeout or TIMEOUT)
        rx = re.compile(pattern)
        while True:
            line = self._next_line()
            while line is not None:
                if rx.search(line):
                    return line
                line = self._next_line()
            if self.closed or time.time() >= deadline:
                return None
            self._fill(deadline)

    def drain(self, duration=0.3):
        """Toutes les lignes reçues pendant duration secondes."""
        deadline = time.time() + duration
        lines = []
        while time.time() < deadline and not self.closed:
            self._fill(deadline)
        line = self._next_line()
        while line is not None:
            lines.append(line)
            line = self._next_line()
        return lines

    def wait_closed(self, timeout=None):
        """True si le serveur ferme la connexion avant timeout."""
        deadline = time.time() + (timeout or TIMEOUT)
        while not self.closed and time.time() < deadline:
            self._fill(deadline)
            self.buf = b""
        return self.closed

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


def register(port, nick, user=None):
    c = Client(port)
    c.line("PASS " + PASSWORD)
    c.line("NICK " + nick)
    c.line("USER %s 0 * :%s" % (user or nick, nick))
    if not c.expect(r" 001 " + re.escape(nick) + " "):
        raise AssertionError("%s n'a pas reçu 001" % nick)
    c.drain(0.1)
    return c


def alive(port):
    """Le serveur répond-il encore ? Un nouveau client s'enregistre et reçoit PONG."""
    try:
        c = register(port, "probe%d" % (int(time.time() * 1000) % 100000))
        c.line("PING alive")
        ok = c.expect(r"PONG .*alive") is not None
        c.line("QUIT")
        c.close()
        return ok
    except (OSError, AssertionError):
        return False


# ---------------------------------------------------------------------------
# Le serveur
# ---------------------------------------------------------------------------

class Server:
    def __init__(self, binary, port, valgrind_log=None, fd_limit=None):
        """fd_limit : nombre maximal de fd ouverts par le serveur (comme ulimit -n)."""
        cmd = [binary, str(port), PASSWORD]
        limit = None
        if fd_limit:
            limit = lambda: resource.setrlimit(resource.RLIMIT_NOFILE, (fd_limit, fd_limit))
        if valgrind_log:
            cmd = ["valgrind", "--leak-check=full", "--show-leak-kinds=all",
                   "--track-fds=yes", "--error-exitcode=42",
                   "--log-file=" + valgrind_log] + cmd
        self.log = tempfile.TemporaryFile()
        self.proc = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, preexec_fn=limit,
                                     stdout=self.log, stderr=subprocess.STDOUT)
        deadline = time.time() + 15
        while time.time() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError("le serveur s'est arrêté au démarrage :\n" + self.output())
            try:
                socket.create_connection((HOST, port), timeout=0.5).close()
                return
            except OSError:
                time.sleep(0.1)
        raise RuntimeError("le serveur n'écoute pas sur le port %d" % port)

    def running(self):
        return self.proc.poll() is None

    def stop(self):
        """Ctrl+C. Renvoie le code de sortie, ou None si le serveur ne s'arrête pas."""
        if self.running():
            self.proc.send_signal(signal.SIGINT)
        try:
            return self.proc.wait(timeout=30)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
            return None

    def output(self):
        self.log.seek(0)
        return self.log.read().decode(errors="replace")

    def cpu_seconds(self):
        """Temps processeur consommé par le serveur (lu dans /proc), ou None hors de Linux."""
        try:
            with open("/proc/%d/stat" % self.proc.pid) as f:
                fields = f.read().rsplit(")", 1)[1].split()
            return (int(fields[11]) + int(fields[12])) / float(os.sysconf("SC_CLK_TCK"))
        except (OSError, ValueError, IndexError):
            return None


# ---------------------------------------------------------------------------
# Scénarios
# ---------------------------------------------------------------------------

def test_arguments(binary, port):
    """Mauvais arguments : le serveur refuse et s'arrête aussitôt (code != 0)."""
    cases = [
        ([], "sans argument"),
        (["6667"], "un seul argument"),
        (["6667", "pw", "x"], "trois arguments"),
        (["abc", "pw"], "port non numérique"),
        (["0", "pw"], "port 0"),
        (["65536", "pw"], "port 65536"),
        (["-1", "pw"], "port négatif"),
        (["6667", ""], "mot de passe vide"),
        (["6667", ":secret"], "mot de passe qui commence par ':'"),
        ([str(port), "pw"], "port déjà utilisé par le serveur en cours"),
    ]
    for args, label in cases:
        try:
            r = subprocess.run([binary] + args, stdin=subprocess.DEVNULL,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=5)
            check(r.returncode != 0 and r.stderr.strip() != b"",
                  "arguments : %s -> erreur sur stderr et code != 0" % label)
        except subprocess.TimeoutExpired:
            check(False, "arguments : %s -> le serveur ne s'arrête pas" % label)


def test_registration(port):
    c = Client(port)
    c.line("PASS " + PASSWORD)
    c.line("NICK reg1")
    c.line("USER reg1 0 * :Reg One")
    for code in ("001", "002", "003", "004", "376"):
        check(c.expect(r" %s reg1 " % code) is not None, "enregistrement : %s reçu" % code)
    c.line("PASS " + PASSWORD)
    check(c.expect(r" 462 ") is not None, "PASS après l'enregistrement -> 462")
    c.line("USER x 0 * :x")
    check(c.expect(r" 462 ") is not None, "USER après l'enregistrement -> 462")
    c.line("FOOBAR")
    check(c.expect(r" 421 reg1 FOOBAR") is not None, "commande inconnue -> 421")
    c.line("PING jeton42")
    check(c.expect(r"PONG .*jeton42") is not None, "PING -> PONG avec le jeton")

    d = Client(port)
    d.line("PASS mauvais")
    d.line("NICK reg2")
    d.line("USER reg2 0 * :x")
    check(d.expect(r" 464 ") is not None, "mauvais mot de passe -> 464")
    check(d.wait_closed(), "mauvais mot de passe -> connexion fermée")
    d.close()

    d = Client(port)
    d.line("NICK reg3")
    d.line("USER reg3 0 * :x")
    check(d.expect(r" 464 ") is not None, "sans PASS -> 464")
    check(d.wait_closed(), "sans PASS -> connexion fermée")
    d.close()

    d = Client(port)
    d.line("JOIN #avant")
    check(d.expect(r" 451 ") is not None, "commande avant l'enregistrement -> 451")
    d.line("pass " + PASSWORD)
    d.line("user reg4 0 * :x")     # USER avant NICK, commandes en minuscules
    d.line("nick reg4")
    check(d.expect(r" 001 reg4 ") is not None, "USER avant NICK, en minuscules -> 001")

    e = Client(port)
    e.line("PASS " + PASSWORD)
    e.line("NICK REG1")
    check(e.expect(r" 433 ") is not None, "pseudo déjà pris (autre casse) -> 433")
    e.line("NICK 1abc")
    check(e.expect(r" 432 ") is not None, "pseudo invalide -> 432")
    e.line("NICK")
    check(e.expect(r" 431 ") is not None, "NICK sans paramètre -> 431")

    # Un client qui ne donne pas le mot de passe ne réserve pas un pseudo.
    s = Client(port)
    s.line("NICK reg5")
    s.drain(0.2)
    try:
        register(port, "reg5").close()
        check(True, "pseudo choisi par un client sans PASS : libre pour un vrai client")
    except AssertionError:
        check(False, "pseudo choisi par un client sans PASS : libre pour un vrai client")
    for x in (c, d, e, s):
        x.close()


def test_partial_packets(port):
    """Le test du sujet : une commande envoyée en plusieurs morceaux (com^Dman^Dd)."""
    c = Client(port)
    for piece in ("PA", "SS " + PASSWORD + "\r", "\nNI", "CK part", "ial\r\nUSER p 0", " * :p\r\n"):
        c.send(piece)
        time.sleep(0.15)
    check(c.expect(r" 001 partial ") is not None, "commandes coupées en 6 paquets -> 001")

    c.send("PING a\r\nPING b\r\nPING c\r\n")
    got = [c.expect(r"PONG .*" + t) for t in ("a", "b", "c")]
    check(all(got), "3 commandes dans un seul paquet -> 3 PONG, dans l'ordre")

    c.send("\r\n\r\n   \r\n")
    c.line("PING vide")
    check(c.expect(r"PONG .*vide") is not None, "lignes vides ignorées")
    c.close()


def test_channels(port):
    a = register(port, "alice")
    b = register(port, "bob")
    c = register(port, "carol")

    a.line("JOIN #e2e")
    check(a.expect(r"^:alice!\S+ JOIN #e2e") is not None, "JOIN : écho au créateur")
    check(a.expect(r" 353 alice = #e2e :@alice$") is not None, "JOIN : 353 avec @alice")
    check(a.expect(r" 366 alice #e2e ") is not None, "JOIN : 366")

    b.line("JOIN #E2E")
    check(a.expect(r"^:bob!\S+ JOIN #e2e") is not None, "JOIN (autre casse) : vu par les membres")
    check(b.expect(r" 353 bob = #e2e :@alice bob$") is not None, "JOIN : 353 avec les deux membres")
    b.drain()

    b.line("PRIVMSG #e2e :bonjour le canal")
    check(a.expect(r"^:bob!\S+ PRIVMSG #e2e :bonjour le canal$") is not None,
          "PRIVMSG canal : reçu par les membres")
    check(not any("PRIVMSG" in l for l in b.drain()), "PRIVMSG canal : pas renvoyé à l'expéditeur")
    a.line("PRIVMSG bob :en privé")
    check(b.expect(r"^:alice!\S+ PRIVMSG bob :en privé$") is not None, "PRIVMSG vers un pseudo")
    c.line("PRIVMSG #e2e :intrus")
    check(c.expect(r" 404 ") is not None, "PRIVMSG d'un non-membre -> 404")
    check(not any("intrus" in l for l in a.drain()), "PRIVMSG d'un non-membre : non relayé")
    a.line("PRIVMSG personne :x")
    check(a.expect(r" 401 ") is not None, "PRIVMSG vers un pseudo inconnu -> 401")
    a.line("PRIVMSG bob")
    check(a.expect(r" 412 ") is not None, "PRIVMSG sans texte -> 412")

    # TOPIC et +t
    b.line("TOPIC #e2e :sujet libre")
    check(a.expect(r"TOPIC #e2e :sujet libre") is not None, "TOPIC sans +t : un membre le change")
    a.line("MODE #e2e +t")
    check(b.expect(r"MODE #e2e \+t") is not None, "MODE +t : annoncé aux membres")
    b.line("TOPIC #e2e :refusé")
    check(b.expect(r" 482 ") is not None, "TOPIC +t par un non-opérateur -> 482")
    b.line("TOPIC #e2e")
    check(b.expect(r" 332 bob #e2e :sujet libre") is not None, "TOPIC (lecture) -> 332")

    # KICK
    b.line("KICK #e2e alice")
    check(b.expect(r" 482 ") is not None, "KICK par un non-opérateur -> 482")
    a.line("KICK #e2e bob :dehors")
    check(b.expect(r"KICK #e2e bob :dehors") is not None, "KICK : vu par la victime")
    a.drain()
    b.line("PRIVMSG #e2e :encore là ?")
    check(b.expect(r" 404 ") is not None, "après KICK : plus membre -> 404")

    # +i et INVITE
    a.line("MODE #e2e +i")
    a.drain()
    c.line("JOIN #e2e")
    check(c.expect(r" 473 ") is not None, "JOIN sur +i sans invitation -> 473")
    a.line("INVITE carol #e2e")
    check(a.expect(r" 341 alice carol #e2e") is not None, "INVITE -> 341")
    check(c.expect(r"INVITE carol :#e2e") is not None, "INVITE : reçu par l'invitée")
    c.line("JOIN #e2e")
    check(c.expect(r"^:carol!\S+ JOIN #e2e") is not None, "JOIN sur +i après invitation")

    # +k
    d = register(port, "dave")
    a.line("MODE #e2e -i+k secret")
    check(a.expect(r"MODE #e2e -i\+k secret") is not None, "MODE -i+k : annoncé en une ligne")
    d.line("JOIN #e2e mauvaise")
    check(d.expect(r" 475 ") is not None, "JOIN avec une mauvaise clé -> 475")
    d.line("JOIN #e2e secret")
    check(d.expect(r"^:dave!\S+ JOIN #e2e") is not None, "JOIN avec la bonne clé")

    # +l
    e = register(port, "eve")
    a.line("MODE #e2e +l 3")
    a.drain()
    e.line("JOIN #e2e secret")
    check(e.expect(r" 471 ") is not None, "JOIN sur un canal plein (+l 3) -> 471")
    a.line("MODE #e2e +l abc")
    a.line("MODE #e2e")
    check(a.expect(r" 324 alice #e2e \+tkl secret 3$") is not None,
          "MODE (lecture) -> 324 ; +l abc refusé")
    e.line("MODE #e2e")
    check(e.expect(r" 324 eve #e2e \+tkl \* 3$") is not None, "MODE (lecture) d'un non-membre : clé cachée")
    a.line("MODE #e2e +z")
    check(a.expect(r" 472 ") is not None, "mode inconnu -> 472")

    # +o / -o
    a.line("MODE #e2e +o carol")
    check(d.expect(r"MODE #e2e \+o carol") is not None, "MODE +o : annoncé")
    c.line("KICK #e2e dave")
    check(a.expect(r"KICK #e2e dave") is not None, "un opérateur nommé par +o peut KICK")
    a.line("MODE #e2e -o carol")
    c.drain()
    c.line("KICK #e2e alice")
    check(c.expect(r" 482 ") is not None, "après -o : KICK refusé -> 482")

    # PART
    c.line("PART #e2e :au revoir")
    check(a.expect(r"^:carol!\S+ PART #e2e :au revoir") is not None, "PART : vu par les membres")
    c.line("PART #e2e")
    check(c.expect(r" 442 ") is not None, "PART d'un canal quitté -> 442")
    for x in (a, b, c, d, e):
        x.close()


def test_quit(port):
    a = register(port, "qa")
    b = register(port, "qb")
    a.line("JOIN #q")
    b.line("JOIN #q")
    a.drain()
    b.drain()

    b.line("QUIT :à plus")
    check(a.expect(r"^:qb!\S+ QUIT :Quit: à plus") is not None, "QUIT : vu par les autres membres")
    check(b.expect(r"^ERROR ") is not None, "QUIT : ERROR envoyé au client qui part")
    check(b.wait_closed(), "QUIT : connexion fermée par le serveur")
    b.close()

    c = register(port, "qc")
    c.line("JOIN #q")
    a.drain()
    c.close()      # le client disparaît sans QUIT (terminal fermé, kill -9)
    check(a.expect(r"^:qc!\S+ QUIT ") is not None, "départ sans QUIT : les autres reçoivent QUIT")

    try:
        register(port, "qc").close()
        check(True, "pseudo d'un client parti : de nouveau libre")
    except AssertionError:
        check(False, "pseudo d'un client parti : de nouveau libre")
    a.close()

    # Comme printf '...' | nc -N : le client envoie tout, ferme son côté écriture, puis lit.
    h = Client(port)
    h.send("PASS %s\r\nNICK half\r\nUSER half 0 * :h\r\n" % PASSWORD)
    h.sock.shutdown(socket.SHUT_WR)
    check(h.expect(r" 001 half ") is not None, "demi-fermeture après les commandes : les réponses arrivent")
    check(h.wait_closed(), "demi-fermeture : le serveur ferme ensuite la connexion")
    h.close()

    # Un client qui envoie QUIT sans jamais lire ce qui l'attend (environ 600 Ko de PONG).
    watch = register(port, "watch")
    watch.line("JOIN #stuck")
    stuck = Client(port, small_buffers=True)
    stuck.send("PASS %s\r\nNICK stuck\r\nUSER stuck 0 * :s\r\nJOIN #stuck\r\n" % PASSWORD)
    stuck.send(("PING " + "p" * 400 + "\r\n") * 1500)
    stuck.line("QUIT")
    # Le QUIT relayé à watch dit quand le serveur a fini de lire tout ce que stuck a envoyé.
    check(watch.expect(r"^:stuck!\S+ QUIT ", timeout=TIMEOUT * 5) is not None,
          "QUIT sans lire ses réponses : vu par les autres membres")
    try:
        register(port, "stuck").close()
        check(True, "QUIT sans lire ses réponses : le client est retiré, son pseudo est libre")
    except AssertionError:
        check(False, "QUIT sans lire ses réponses : le client est retiré, son pseudo est libre")
    stuck.close()
    watch.close()


def test_robustness(port, heavy):
    # Une ligne sans fin, plus longue que ce que le serveur garde en attente.
    c = register(port, "long1")
    try:
        c.send("PRIVMSG long1 :" + "x" * 20000)
    except OSError:
        pass
    check(c.wait_closed(5), "ligne sans \\r\\n de 20000 octets -> client déconnecté")
    c.close()
    check(alive(port), "le serveur répond après la ligne trop longue")

    # Une ligne trop longue mais terminée : coupée, pas de plantage.
    a = register(port, "long2")
    b = register(port, "long3")
    a.line("PRIVMSG long3 :" + "y" * 1000)
    got = b.expect(r"PRIVMSG long3 :y+$")
    check(got is not None and len(got) < 600, "ligne de plus de 512 octets : coupée puis relayée")

    # Octets bizarres : nul, contrôle, non-UTF-8.
    a.send(b"\x00\x01\xff\xfe\r\nPRIVMSG long3 :\x07\x1b[31m\r\n")
    check(alive(port), "octets nuls / de contrôle / non-UTF-8 : le serveur tient")
    a.close()
    b.close()

    # Beaucoup de clients en même temps.
    n = 60 if heavy else 20
    clients = []
    try:
        for i in range(n):
            clients.append(register(port, "many%d" % i))
        check(True, "%d clients enregistrés en même temps" % n)
    except (OSError, AssertionError):
        check(False, "%d clients enregistrés en même temps (échec au n°%d)" % (n, len(clients)))
    for x in clients:
        x.line("JOIN #foule")
    for x in clients:
        x.drain(0.05)
    if clients:
        clients[0].line("PRIVMSG #foule :à tous")
        received = sum(1 for x in clients[1:] if x.expect(r"PRIVMSG #foule :à tous"))
        check(received == len(clients) - 1, "PRIVMSG reçu par les %d autres membres" % (len(clients) - 1))
    for x in clients:
        x.close()

    # Un client qui ne lit plus (comme nc suspendu par Ctrl+Z) pendant qu'un autre parle beaucoup.
    slow = register(port, "slow")
    talk = register(port, "talk")
    slow.line("JOIN #flood")
    talk.line("JOIN #flood")
    talk.drain()
    count = 2000 if heavy else 300
    msg = "PRIVMSG #flood :" + "z" * 400 + "\r\n"
    start = time.time()
    try:
        for _ in range(count):
            talk.send(msg)
    except OSError:
        pass
    talk.line("PING flood")
    check(talk.expect(r"PONG .*flood", timeout=TIMEOUT * 5) is not None,
          "client qui ne lit plus + %d messages : les autres restent servis" % count)
    if VERBOSE:
        print("    (flood envoyé en %.1f s)" % (time.time() - start))
    check(alive(port), "le serveur répond après le flood")
    slow.close()
    talk.close()


def test_fd_limit(binary):
    """Plus de fd libre : les connexions en trop sont refusées, le serveur ne tourne pas à vide."""
    port = free_port()
    server = Server(binary, port, fd_limit=24)
    clients = []
    try:
        first = register(port, "fd0")
        second = register(port, "fd1")
        first.line("JOIN #fd")
        second.line("JOIN #fd")
        first.drain()
        for _ in range(30):                 # plus de connexions que de fd disponibles
            clients.append(Client(port))
        check(clients[-1].wait_closed(), "plus de fd libre : la connexion en trop est fermée")
        before = server.cpu_seconds()
        time.sleep(1.0)
        after = server.cpu_seconds()
        if before is not None and after is not None:
            check(after - before < 0.5,
                  "plus de fd libre : le serveur attend dans poll (%.2f s de CPU en 1 s)" % (after - before))
        first.line("PING fd")
        check(first.expect(r"PONG .*fd") is not None, "plus de fd libre : les clients déjà là restent servis")
        second.close()                      # une place se libère...
        first.expect(r"^:fd1!\S+ QUIT ")    # ... et le serveur l'a vu
        check(alive(port), "une place libérée : un nouveau client est accepté")
        first.close()
    finally:
        for x in clients:
            x.close()
        check(server.stop() == 0, "serveur à 24 fd : arrêt propre")


# ---------------------------------------------------------------------------
# Programme principal
# ---------------------------------------------------------------------------

def check_valgrind(log_path):
    try:
        with open(log_path) as f:
            log = f.read()
    except OSError:
        check(False, "valgrind : journal introuvable")
        return
    m = re.search(r"ERROR SUMMARY: (\d+) errors", log)
    check(m is not None and m.group(1) == "0", "valgrind : 0 erreur mémoire")
    check("All heap blocks were freed" in log or "in use at exit: 0 bytes" in log,
          "valgrind : toute la mémoire est libérée à l'arrêt")
    # Chaque fd ouvert à l'arrêt est décrit par un bloc "Open file descriptor N: ..." ou,
    # pour un socket, "Open AF_INET6 socket N: ...". Les fd hérités (dont le journal de
    # valgrind lui-même) ne sont pas ceux du serveur.
    blocks = re.split(r"==\d+== Open ", log)[1:]
    leaked = []
    for block in blocks:
        m = re.match(r"[^\n:]*?(\d+):", block)
        if m and int(m.group(1)) > 2 and "<inherited from parent>" not in block:
            leaked.append(m.group(1))
    check("FILE DESCRIPTORS" in log and not leaked,
          "valgrind : aucun fd ouvert par le serveur ne reste ouvert à l'arrêt%s"
          % (" (fd " + ", ".join(leaked) + ")" if leaked else ""))
    if _failed:
        print("    journal valgrind : " + log_path)
    else:
        os.remove(log_path)


def main():
    global TIMEOUT, VERBOSE
    args = sys.argv[1:]
    use_valgrind = "--valgrind" in args
    VERBOSE = "--verbose" in args
    args = [a for a in args if not a.startswith("--")]
    if len(args) != 1:
        print(__doc__)
        return 2
    binary = os.path.abspath(args[0])
    if not os.access(binary, os.X_OK):
        print("introuvable ou non exécutable : " + binary)
        return 2
    if use_valgrind:
        TIMEOUT = 8.0

    port = free_port()
    vlog = None
    if use_valgrind:
        vlog = os.path.join(tempfile.gettempdir(), "ircserv_valgrind_%d.log" % os.getpid())
    print("ircserv sur le port %d%s" % (port, " (sous valgrind)" if use_valgrind else ""))
    server = Server(binary, port, vlog)

    scenarios = [
        ("arguments", lambda: test_arguments(binary, port)),
        ("enregistrement", lambda: test_registration(port)),
        ("paquets partiels", lambda: test_partial_packets(port)),
        ("canaux et modes", lambda: test_channels(port)),
        ("départs", lambda: test_quit(port)),
        ("robustesse", lambda: test_robustness(port, not use_valgrind)),
    ]
    if not use_valgrind:    # valgrind a lui-même besoin de beaucoup de fd
        scenarios.append(("limite de fd", lambda: test_fd_limit(binary)))
    for name, run in scenarios:
        print("  - " + name)
        try:
            run()
        except Exception as exc:  # un scénario qui plante ne doit pas arrêter les autres
            check(False, "%s : exception %s: %s" % (name, type(exc).__name__, exc))
        if not server.running():
            check(False, "le serveur s'est arrêté pendant « %s »" % name)
            break

    code = server.stop()
    check(code is not None, "Ctrl+C : le serveur s'arrête")
    if use_valgrind:
        check(code == 0, "Ctrl+C : code de sortie 0 sous valgrind (%s)" % code)
        check_valgrind(vlog)
    else:
        check(code == 0, "Ctrl+C : code de sortie 0 (%s)" % code)

    print("%d vérifications, %d échec(s)" % (_passed + len(_failed), len(_failed)))
    if _failed and VERBOSE:
        print("--- sortie du serveur ---")
        print(server.output()[-3000:])
    return 1 if _failed else 0


if __name__ == "__main__":
    sys.exit(main())
