#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

#include <string>

// L'aiguillage : lignes ignorées, refus avant l'enregistrement, PING, commande inconnue.
void	testDispatch()
{
	World	w;
	Client&	alice = w.connect(4);

	w.line(alice, "");								// lignes ignorées en silence
	w.line(alice, "    ");
	w.line(alice, ":prefixseul");
	w.line(alice, "CAP LS 302");
	w.line(alice, "PONG ircserv");
	CHECK_EQ(sent(alice), "");

	w.line(alice, "JOIN #a");						// rien n'est permis avant l'enregistrement
	CHECK_EQ(sent(alice), ":ircserv 451 * :You have not registered\r\n");
	w.line(alice, "FOO");
	CHECK_EQ(sent(alice), ":ircserv 451 * :You have not registered\r\n");

	alice.setNick("alice");
	alice.setRegistered(true);

	w.line(alice, "PING abc");
	CHECK_EQ(sent(alice), ":ircserv PONG ircserv :abc\r\n");
	w.line(alice, "ping abc");
	CHECK_EQ(sent(alice), ":ircserv PONG ircserv :abc\r\n");
	w.line(alice, "PING");
	CHECK_EQ(sent(alice), ":ircserv 409 alice :No origin specified\r\n");
	w.line(alice, "FOO bar");
	CHECK_EQ(sent(alice), ":ircserv 421 alice FOO :Unknown command\r\n");
}

// Une ligne IRC fait 512 octets au plus avec son "\r\n", donc 510 caractères utiles
// (RFC 2812, 2.3). Ce qui dépasse est coupé.
void	testLineLimit()
{
	World				w;
	Client&				alice = w.login(4, "alice");
	Client&				bob = w.login(5, "bob");
	const std::string	start = "PRIVMSG bob :";				// 13 caractères
	const std::string	relayed = ":alice!alice@127.0.0.1 " + start + std::string(497, 'A') + "\r\n";

	w.line(alice, start + std::string(497, 'A'));				// 510 caractères : entière
	CHECK_EQ(sent(bob), relayed);
	w.line(alice, start + std::string(600, 'A'));				// trop longue : coupée à 510
	CHECK_EQ(sent(bob), relayed);

	// Sans limite, une seule ligne avec la même cible répétée des centaines de fois
	// remplissait le buffer d'envoi de bob, et le serveur finissait par le déconnecter.
	std::string	targets;
	for (int i = 0; i < 500; ++i)
		targets += "bob,";
	w.line(alice, "PRIVMSG " + targets + " :" + std::string(2000, 'A'));
	CHECK(sent(bob).size() < 100000);
}
