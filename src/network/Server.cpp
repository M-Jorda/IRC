#include "network/Server.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <exception>
#include <iostream>
#include <stdexcept>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

// Taille lue par recv à chaque POLLIN : le reste éventuel arrive au tour suivant.
static const std::size_t	RECV_SIZE = 4096;

// Mis à 1 par SIGINT / SIGTERM / SIGQUIT : la boucle s'arrête et le destructeur ferme tout.
static volatile sig_atomic_t	g_stop = 0;

static void	onStopSignal(int signum)
{
	(void)signum;
	g_stop = 1;
}

// Erreur fatale au démarrage : "<appel>: <raison système>" (I2-2). Ne ferme rien :
// c'est le destructeur qui ferme le fd déjà ouvert (I2-1).
static std::runtime_error	sysError(const char* call)
{
	return std::runtime_error(std::string(call) + ": " + std::strerror(errno));
}

// Sans SA_RESTART : un signal interrompt poll (EINTR), la boucle voit alors g_stop.
// SIGPIPE ignoré : un send vers un client parti renvoie -1 au lieu de tuer le serveur.
static void	installSignalHandlers()
{
	struct sigaction	sa;

	std::memset(&sa, 0, sizeof(sa));
	sa.sa_handler = onStopSignal;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	if (sigaction(SIGINT, &sa, NULL) == -1
		|| sigaction(SIGTERM, &sa, NULL) == -1
		|| sigaction(SIGQUIT, &sa, NULL) == -1)
		throw sysError("sigaction");
	if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
		throw sysError("signal");
}

// Adresse du client en texte (D3 / A-3) : un client IPv4 reçu sur le socket double pile
// arrive en "::ffff:a.b.c.d" et est rendu en "a.b.c.d" ; un texte qui commence par ':'
// (ex. "::1") reçoit un '0' devant, car un paramètre IRC ne peut pas commencer par ':'.
static std::string	addressToText(const sockaddr_storage& addr)
{
	char		text[INET6_ADDRSTRLEN];
	const char*	ok = NULL;

	if (addr.ss_family == AF_INET6)
	{
		const sockaddr_in6*		a6 = reinterpret_cast<const sockaddr_in6*>(&addr);
		const unsigned char*	b = a6->sin6_addr.s6_addr;
		bool					mapped = (b[10] == 0xff && b[11] == 0xff);

		for (int i = 0; i < 10 && mapped; ++i)
			if (b[i] != 0)
				mapped = false;
		if (mapped)
			ok = inet_ntop(AF_INET, b + 12, text, sizeof(text));
		else
			ok = inet_ntop(AF_INET6, &a6->sin6_addr, text, sizeof(text));
	}
	else if (addr.ss_family == AF_INET)
	{
		const sockaddr_in*	a4 = reinterpret_cast<const sockaddr_in*>(&addr);
		ok = inet_ntop(AF_INET, &a4->sin_addr, text, sizeof(text));
	}
	if (ok == NULL)
		return "unknown";

	std::string	host(text);
	if (host[0] == ':')
		host = "0" + host;
	return host;
}

Server::Server(int port, const std::string& password)
	: _port(port), _password(password), _listenFd(-1), _spareFd(-1), _clients(), _handler(*this)
{
}

// Server possède tous les fd : il ferme ceux des clients encore là, le fd de réserve,
// puis le fd d'écoute.
Server::~Server()
{
	for (std::map<int, Client>::iterator it = _clients.begin(); it != _clients.end(); ++it)
		close(it->first);
	if (_spareFd != -1)
		close(_spareFd);
	if (_listenFd != -1)
		close(_listenFd);
}

// ============================================================================
// Démarrage : socket d'écoute
// ============================================================================

void Server::start()
{
	int	family = openSocket();

	bindAddress(family);
	if (listen(_listenFd, SOMAXCONN) == -1)
		throw sysError("listen");
	// accept ne bloquera jamais, même si le client est reparti entre poll et accept.
	// Seule forme de fcntl autorisée par le sujet (IV.2).
	if (fcntl(_listenFd, F_SETFL, O_NONBLOCK) == -1)
		throw sysError("fcntl");
	// Un socket qui ne sert à rien d'autre qu'à occuper un fd : voir refuseClient.
	_spareFd = socket(AF_INET, SOCK_STREAM, 0);
	if (_spareFd == -1)
		throw sysError("socket");
}

// Ouvre le socket d'écoute : IPv6 double pile (accepte aussi IPv4), sinon IPv4 seul (D3).
// Renvoie la famille ouverte, AF_INET6 ou AF_INET.
int Server::openSocket()
{
	int	family = AF_INET6;

	_listenFd = socket(AF_INET6, SOCK_STREAM, 0);
	if (_listenFd != -1)
	{
		int	off = 0;
		if (setsockopt(_listenFd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off)) == -1)
			throw sysError("setsockopt(IPV6_V6ONLY)");
	}
	else
	{
		family = AF_INET;
		_listenFd = socket(AF_INET, SOCK_STREAM, 0);
		if (_listenFd == -1)
			throw sysError("socket");
	}

	// Relancer le serveur juste après l'avoir arrêté sans "Address already in use".
	int	on = 1;
	if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1)
		throw sysError("setsockopt(SO_REUSEADDR)");
	return family;
}

// Attache le socket au port, sur toutes les interfaces (D4).
// htons : le port doit être en ordre des octets réseau (gros-boutiste).
void Server::bindAddress(int family)
{
	int	ret;

	if (family == AF_INET6)
	{
		sockaddr_in6	addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin6_family = AF_INET6;
		addr.sin6_port = htons(static_cast<uint16_t>(_port));
		addr.sin6_addr = in6addr_any;
		ret = bind(_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
	}
	else
	{
		sockaddr_in	addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_port = htons(static_cast<uint16_t>(_port));
		addr.sin_addr.s_addr = htonl(INADDR_ANY);
		ret = bind(_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
	}
	if (ret == -1)
		throw sysError("bind");
}

// ============================================================================
// Boucle principale : UN SEUL poll pour tout (sujet IV.1)
// ============================================================================

// Chaque tour : 1) refaire la liste des fd surveillés, 2) un seul poll, 3) traiter les fd
// prêts, 4) retirer les clients partis. Le tableau est refait à chaque tour à partir du
// registre : on n'y ajoute ni n'y retire rien pendant qu'on le parcourt.
void Server::run()
{
	std::vector<pollfd>	fds;

	installSignalHandlers();
	std::cout << "ircserv listening on port " << _port << std::endl;
	while (!g_stop)
	{
		buildPollSet(fds);
		if (poll(&fds[0], fds.size(), -1) == -1)
		{
			if (errno == EINTR)		// signal reçu : on revérifie g_stop (D6)
				continue;
			throw sysError("poll");
		}
		for (std::size_t i = 0; i < fds.size(); ++i)
		{
			if (fds[i].fd == _listenFd)
			{
				if (fds[i].revents & POLLIN)
					acceptClient();
				continue;
			}
			// Le client est forcément encore là : on ne retire qu'en fin de tour.
			std::map<int, Client>::iterator	it = _clients.find(fds[i].fd);
			if (it == _clients.end())
				continue;
			try
			{
				handleEvents(it->second, fds[i]);
			}
			catch (const std::exception& e)	// bad_alloc, ou exception venue de la moitié B
			{
				std::cerr << "fd " << it->first << ": " << e.what() << std::endl;
				it->second.kill();
			}
		}
		removeClosedClients();
	}
	std::cout << "ircserv: shutting down" << std::endl;
}

// Fd d'écoute toujours en tête. Un client est écouté (POLLIN) tant qu'il ne part pas,
// et surveillé en écriture (POLLOUT) seulement s'il a quelque chose à recevoir :
// sinon poll se réveillerait sans arrêt.
void Server::buildPollSet(std::vector<pollfd>& fds) const
{
	pollfd	p;

	fds.clear();
	p.fd = _listenFd;
	p.events = POLLIN;
	p.revents = 0;
	fds.push_back(p);
	for (std::map<int, Client>::const_iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		p.fd = it->first;
		p.events = 0;
		if (!it->second.isClosing())
			p.events |= POLLIN;
		if (it->second.hasOutput())
			p.events |= POLLOUT;
		p.revents = 0;
		fds.push_back(p);
	}
}

// Un seul accept par POLLIN : boucler jusqu'à l'échec obligerait à lire errno.
// Les autres connexions en attente gardent le fd d'écoute prêt : prochain tour.
void Server::acceptClient()
{
	sockaddr_storage	addr;
	socklen_t			len = sizeof(addr);
	int					fd = accept(_listenFd, reinterpret_cast<sockaddr*>(&addr), &len);

	if (fd == -1)		// client reparti entre poll et accept, ou plus de fd
	{
		refuseClient();
		return;
	}
	// Sous Linux, le fd rendu par accept n'hérite pas de O_NONBLOCK.
	if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
	{
		close(fd);
		return;
	}
	try
	{
		std::string	host = addressToText(addr);
		_clients.insert(std::make_pair(fd, Client(fd, host)));
		std::cout << "new connection: " << host << " (fd " << fd << ")" << std::endl;
	}
	catch (const std::exception& e)	// bad_alloc : on refuse ce client, le serveur continue
	{
		if (_clients.find(fd) == _clients.end())
			close(fd);
		std::cerr << "accept: " << e.what() << std::endl;
	}
}

// accept a échoué. S'il ne reste plus de fd libre, la connexion attend toujours dans la file
// du socket d'écoute : poll le dirait prêt à chaque tour, sans fin, et le serveur tournerait
// à vide (100 % de CPU). On rend donc le fd de réserve, le temps d'accepter cette connexion
// et de la fermer aussitôt : le client est refusé, la file est vidée.
// Si accept avait échoué parce que le client était déjà reparti, le second accept échoue
// lui aussi et rien ne change.
void Server::refuseClient()
{
	int	fd;

	if (_spareFd != -1)
		close(_spareFd);
	fd = accept(_listenFd, NULL, NULL);
	if (fd != -1)
	{
		close(fd);
		std::cerr << "accept: no file descriptor left, connection refused" << std::endl;
	}
	_spareFd = socket(AF_INET, SOCK_STREAM, 0);
}

// ============================================================================
// Un client : réception, envoi, déconnexion
// ============================================================================

// Appelé à chaque tour pour chaque client, avec ce que poll surveillait pour lui (p.events)
// et ce qu'il a trouvé (p.revents, 0 s'il ne s'est rien passé).
void Server::handleEvents(Client& c, const pollfd& p)
{
	if (c.isDead())
		return;
	if (p.revents & (POLLERR | POLLNVAL))
	{
		c.kill();
		return;
	}
	if (p.revents & POLLIN)
		readFrom(c);
	if (!c.isDead() && (p.revents & POLLOUT))
		writeTo(c);
	// POLLHUP sans données à lire : plus rien ne viendra. Avec POLLIN, recv renverra 0.
	if (!c.isDead() && (p.revents & POLLHUP) && !(p.revents & POLLIN))
		c.kill();
	// Un client qui part n'est pas attendu : on voulait lui écrire (POLLOUT demandé) et son
	// socket ne prend plus rien, c'est qu'il ne lit plus. Ce qu'il lui restait à recevoir est
	// abandonné, sinon il garderait son fd et son pseudo sans limite de temps.
	if (!c.isDead() && c.isClosing() && (p.events & POLLOUT) && !(p.revents & POLLOUT))
		c.kill();
}

// recv seulement après POLLIN : -1 est une vraie erreur, 0 = le client n'écrira plus.
// Jamais d'errno ici (sujet IV.1).
void Server::readFrom(Client& c)
{
	char	buf[RECV_SIZE];
	ssize_t	n;

	if (c.isClosing())
		return;
	n = recv(c.getFd(), buf, sizeof(buf), 0);
	if (n < 0)
	{
		c.kill();
		return;
	}
	// Il a fermé son côté écriture, mais il peut encore lire (printf '...' | nc -N) :
	// ce qui l'attend dans son buffer d'envoi part d'abord, comme après un QUIT.
	if (n == 0)
	{
		c.markClosing();
		return;
	}
	c.appendInput(buf, static_cast<std::size_t>(n));

	// Une ligne à la fois ; on s'arrête si la moitié B a demandé la déconnexion.
	std::string	line;
	while (!c.isClosing() && c.extractLine(line))
		if (!line.empty())
			_handler.handleLine(c, line);
	if (!c.isClosing() && c.inputOverflow())
	{
		std::cerr << "fd " << c.getFd() << ": line too long, disconnecting" << std::endl;
		c.kill();
	}
}

// send seulement après POLLOUT ; il peut n'envoyer qu'une partie : le reste attend
// le prochain POLLOUT. -1 = vraie erreur (jamais d'errno ici).
void Server::writeTo(Client& c)
{
	const std::string&	out = c.getOutput();
	ssize_t				n;

	if (out.empty())
		return;
	n = send(c.getFd(), out.data(), out.size(), 0);
	if (n < 0)
	{
		c.kill();
		return;
	}
	c.consumeOutput(static_cast<std::size_t>(n));
}

void Server::disconnect(Client& c)
{
	c.markClosing();
}

// Retire les clients qui partent et n'ont plus rien à envoyer : la moitié B est prévenue
// (handleDisconnect, B-3) pendant que la fiche est encore valide, puis le fd est fermé.
// On recommence depuis le début après chaque retrait : erase invalide l'itérateur, et
// handleDisconnect a pu marquer d'autres clients.
void Server::removeClosedClients()
{
	bool	removed = true;

	while (removed)
	{
		removed = false;
		for (std::map<int, Client>::iterator it = _clients.begin(); it != _clients.end(); ++it)
		{
			Client&	c = it->second;
			if (!c.isClosing() || c.hasOutput())
				continue;
			try
			{
				_handler.handleDisconnect(c);
			}
			catch (const std::exception& e)
			{
				std::cerr << "fd " << it->first << ": " << e.what() << std::endl;
			}
			std::cout << "disconnected: " << c.getHost() << " (fd " << it->first << ")" << std::endl;
			close(it->first);
			_clients.erase(it);
			removed = true;
			break;
		}
	}
}

// ============================================================================
// Accesseurs pour la moitié B
// ============================================================================

const std::string&	Server::getPassword() const
{
	return _password;
}

std::map<int, Client>&	Server::getClients()
{
	return _clients;
}
