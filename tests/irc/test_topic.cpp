#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// TOPIC : lire le sujet d'un canal (un paramètre) ou le changer (deux paramètres).
void	testTopic()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	w.line(bob, "TOPIC #chan");
	CHECK_EQ(sent(bob), ":ircserv 331 bob #chan :No topic is set\r\n");

	w.line(bob, "TOPIC #chan :Hello there");			// sans +t, tout membre peut changer le sujet
	CHECK_EQ(sent(alice), ":bob!bob@127.0.0.1 TOPIC #chan :Hello there\r\n");
	CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 TOPIC #chan :Hello there\r\n");
	w.line(alice, "TOPIC #chan");
	CHECK_EQ(sent(alice), ":ircserv 332 alice #chan :Hello there\r\n");

	w.line(carol, "JOIN #chan");						// le sujet est donné à l'arrivée
	CHECK_EQ(sent(carol), ":carol!carol@127.0.0.1 JOIN #chan\r\n"
		":ircserv 332 carol #chan :Hello there\r\n"
		":ircserv 353 carol = #chan :@alice bob carol\r\n"
		":ircserv 366 carol #chan :End of /NAMES list\r\n");
	w.line(carol, "PART #chan");
	w.clear();

	w.line(alice, "TOPIC #chan :");						// sujet vide : effacé
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 TOPIC #chan :\r\n");
	CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 TOPIC #chan :\r\n");
	w.line(bob, "TOPIC #chan");
	CHECK_EQ(sent(bob), ":ircserv 331 bob #chan :No topic is set\r\n");

	w.line(alice, "TOPIC");
	CHECK_EQ(sent(alice), ":ircserv 461 alice TOPIC :Not enough parameters\r\n");
	w.line(alice, "TOPIC #nope");
	CHECK_EQ(sent(alice), ":ircserv 403 alice #nope :No such channel\r\n");
	w.line(carol, "TOPIC #chan :x");
	CHECK_EQ(sent(carol), ":ircserv 442 carol #chan :You're not on that channel\r\n");
}
