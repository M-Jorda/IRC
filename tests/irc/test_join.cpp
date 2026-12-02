#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// JOIN : créer un canal (et en devenir opérateur) ou entrer dans un canal existant.
void	testJoin()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");

	w.line(alice, "JOIN #chan");						// création : alice est opératrice
	CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 JOIN #chan\r\n"
		":ircserv 353 alice = #chan :@alice\r\n"
		":ircserv 366 alice #chan :End of /NAMES list\r\n");

	w.line(bob, "JOIN #CHAN");							// même canal, casse ignorée
	CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 JOIN #chan\r\n"
		":ircserv 353 bob = #chan :@alice bob\r\n"
		":ircserv 366 bob #chan :End of /NAMES list\r\n");
	CHECK_EQ(sent(alice), ":bob!bob@127.0.0.1 JOIN #chan\r\n");

	w.line(bob, "JOIN #chan");							// déjà dedans : rien
	CHECK_EQ(sent(bob), "");
	CHECK_EQ(sent(alice), "");

	w.line(alice, "JOIN #a,#b");						// plusieurs canaux
	CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 JOIN #a\r\n"
		":ircserv 353 alice = #a :@alice\r\n"
		":ircserv 366 alice #a :End of /NAMES list\r\n"
		":alice!alice@127.0.0.1 JOIN #b\r\n"
		":ircserv 353 alice = #b :@alice\r\n"
		":ircserv 366 alice #b :End of /NAMES list\r\n");

	w.line(alice, "JOIN");
	CHECK_EQ(sent(alice), ":ircserv 461 alice JOIN :Not enough parameters\r\n");
	w.line(alice, "JOIN chan");
	CHECK_EQ(sent(alice), ":ircserv 403 alice chan :No such channel\r\n");
	w.line(alice, "JOIN #");
	CHECK_EQ(sent(alice), ":ircserv 403 alice # :No such channel\r\n");
}
