#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// WHO : irssi l'envoie tout seul après chaque JOIN, il lui faut une réponse.
void	testWho()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	w.line(bob, "WHO #chan");
	CHECK_EQ(sent(bob), ":ircserv 352 bob #chan alice 127.0.0.1 ircserv alice H@ :0 Real alice\r\n"
		":ircserv 352 bob #chan bob 127.0.0.1 ircserv bob H :0 Real bob\r\n"
		":ircserv 315 bob #chan :End of WHO list\r\n");
	w.line(bob, "WHO #nope");
	CHECK_EQ(sent(bob), ":ircserv 315 bob #nope :End of WHO list\r\n");
	w.line(bob, "WHO");
	CHECK_EQ(sent(bob), ":ircserv 315 bob * :End of WHO list\r\n");
}
