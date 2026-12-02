#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// Sortir d'un canal (PART) ou du serveur (QUIT, ou coupure sans prévenir).
void	testPartQuit()
{
	{	// PART
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		w.line(alice, "JOIN #chan");
		w.line(bob, "JOIN #chan");
		w.line(alice, "JOIN #solo");
		w.clear();

		w.line(bob, "PART #chan :bye");
		CHECK_EQ(sent(alice), ":bob!bob@127.0.0.1 PART #chan :bye\r\n");
		CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 PART #chan :bye\r\n");
		w.line(bob, "PART");
		CHECK_EQ(sent(bob), ":ircserv 461 bob PART :Not enough parameters\r\n");
		w.line(bob, "PART #nope");
		CHECK_EQ(sent(bob), ":ircserv 403 bob #nope :No such channel\r\n");
		w.line(bob, "PART #solo");
		CHECK_EQ(sent(bob), ":ircserv 442 bob #solo :You're not on that channel\r\n");

		w.line(alice, "PART #chan");						// sans raison ; dernier membre
		CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 PART #chan\r\n");
		w.line(bob, "JOIN #chan");							// le canal vide a été supprimé : bob le recrée
		CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 JOIN #chan\r\n"
			":ircserv 353 bob = #chan :@bob\r\n"
			":ircserv 366 bob #chan :End of /NAMES list\r\n");
	}
	{	// QUIT : prévenus une seule fois, même avec deux canaux en commun
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		Client&	carol = w.login(6, "carol");
		w.line(alice, "JOIN #a,#b");
		w.line(bob, "JOIN #a,#b");
		w.clear();

		w.line(alice, "QUIT :gone");
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 QUIT :Quit: gone\r\n");
		CHECK_EQ(sent(carol), "");
		CHECK_EQ(sent(alice), "ERROR :Closing Link: 127.0.0.1 (Quit: gone)\r\n");
		CHECK(w.server.wasDisconnected(4));

		w.handler.handleDisconnect(alice);					// A prévient ensuite : plus rien à faire
		CHECK_EQ(sent(bob), "");

		w.line(bob, "QUIT");								// sans raison
		CHECK_EQ(sent(bob), "ERROR :Closing Link: 127.0.0.1 (Client Quit)\r\n");
	}
	{	// QUIT avant l'enregistrement
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "QUIT");
		CHECK_EQ(sent(alice), "ERROR :Closing Link: 127.0.0.1 (Client Quit)\r\n");
		CHECK(w.server.wasDisconnected(4));
	}
	{	// coupure sans QUIT (B-3)
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		w.line(alice, "JOIN #chan,#solo");
		w.line(bob, "JOIN #chan");
		w.clear();

		w.handler.handleDisconnect(alice);
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 QUIT :Connection closed\r\n");
		w.handler.handleDisconnect(alice);					// deux fois : sans effet
		CHECK_EQ(sent(bob), "");

		w.line(bob, "JOIN #solo");							// #solo était vide : supprimé, bob le recrée
		CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 JOIN #solo\r\n"
			":ircserv 353 bob = #solo :@bob\r\n"
			":ircserv 366 bob #solo :End of /NAMES list\r\n");
		w.line(bob, "PART #chan");							// #chan n'a plus d'opérateur : toujours utilisable
		CHECK_EQ(sent(bob), ":bob!bob@127.0.0.1 PART #chan\r\n");
	}
	{	// NICK : annoncé une fois à ceux qui partagent un canal
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		Client&	carol = w.login(6, "carol");
		w.line(alice, "JOIN #a,#b");
		w.line(bob, "JOIN #a,#b");
		w.clear();

		w.line(alice, "NICK ally");
		CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 NICK :ally\r\n");
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 NICK :ally\r\n");
		CHECK_EQ(sent(carol), "");
	}
}
