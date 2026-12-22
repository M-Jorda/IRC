#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// KICK : un opérateur expulse un membre du canal.
void	testKick()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	w.line(bob, "KICK #chan alice");					// bob n'est pas opérateur
	CHECK_EQ(sent(bob), ":ircserv 482 bob #chan :You're not channel operator\r\n");
	w.line(carol, "KICK #chan bob");					// carol n'est pas dans le canal
	CHECK_EQ(sent(carol), ":ircserv 442 carol #chan :You're not on that channel\r\n");
	w.line(alice, "KICK #chan");
	CHECK_EQ(sent(alice), ":ircserv 461 alice KICK :Not enough parameters\r\n");
	w.line(alice, "KICK #nope bob");
	CHECK_EQ(sent(alice), ":ircserv 403 alice #nope :No such channel\r\n");
	w.line(alice, "KICK #chan ghost");
	CHECK_EQ(sent(alice), ":ircserv 401 alice ghost :No such nick/channel\r\n");
	w.line(alice, "KICK #chan carol");
	CHECK_EQ(sent(alice), ":ircserv 441 alice carol #chan :They aren't on that channel\r\n");
	Client&	dave = w.connect(7);						// a un pseudo, mais n'est pas enregistré :
	w.line(dave, "NICK dave");							// pour les autres, il n'existe pas
	w.line(alice, "KICK #chan dave");
	CHECK_EQ(sent(alice), ":ircserv 401 alice dave :No such nick/channel\r\n");

	w.line(alice, "KICK #chan bob :spam");				// la victime reçoit aussi le message
	CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 KICK #chan bob :spam\r\n");
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 KICK #chan bob :spam\r\n");
	w.line(bob, "PRIVMSG #chan :x");					// bob n'est plus membre
	CHECK_EQ(sent(bob), ":ircserv 404 bob #chan :Cannot send to channel\r\n");

	w.line(bob, "JOIN #chan");
	w.clear();
	w.line(alice, "KICK #chan bob");					// raison par défaut : le pseudo de l'opérateur
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 KICK #chan bob :alice\r\n");
	w.clear();

	w.line(alice, "KICK #chan alice");					// s'expulser soi-même, seul : le canal disparaît
	CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 KICK #chan alice :alice\r\n");
	w.line(bob, "JOIN #chan");
	CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 JOIN #chan\r\n"
		":ircserv 353 bob = #chan :@bob\r\n"
		":ircserv 366 bob #chan :End of /NAMES list\r\n");
}
