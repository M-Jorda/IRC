#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

#include <new>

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
		w.line(bob, "PART ,");								// une liste sans aucun canal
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

// Le client est vraiment détruit après son départ, comme avec le vrai Server.
// Si un canal gardait un pointeur vers lui, la suite s'en servirait : valgrind
// (make leaks) le verrait, et un nouveau client pourrait hériter de ses droits.
void	testClientDestroyed()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");						// alice est opératrice
	w.line(bob, "JOIN #chan");
	w.line(alice, "MODE #chan +i");
	w.line(alice, "INVITE carol #chan");				// carol est seulement invitée
	w.clear();

	w.drop(carol);										// personne ne la voyait : rien n'est annoncé
	CHECK_EQ(sent(bob), "");
	Client&	dave = w.login(6, "dave");					// un nouveau client n'hérite pas de l'invitation
	w.line(dave, "JOIN #chan");
	CHECK_EQ(sent(dave), ":ircserv 473 dave #chan :Cannot join channel (+i)\r\n");

	w.drop(alice);										// l'opératrice disparaît
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 QUIT :Connection closed\r\n");
	Client&	erin = w.login(4, "erin");					// un nouveau client n'hérite pas du rôle d'opérateur
	w.line(erin, "KICK #chan bob");
	CHECK_EQ(sent(erin), ":ircserv 442 erin #chan :You're not on that channel\r\n");

	w.line(bob, "PRIVMSG #chan :encore la");			// le canal parcourt ses membres sans alice
	w.line(bob, "WHO #chan");
	CHECK_EQ(sent(bob), ":ircserv 352 bob #chan bob 127.0.0.1 ircserv bob H :0 Real bob\r\n"
		":ircserv 315 bob #chan :End of WHO list\r\n");
}

// Plus de mémoire au moment de prévenir les voisins d'un départ : le client doit quand même
// sortir de ses canaux, car le vrai Server détruit sa fiche juste après.
void	testDisconnectWithoutMemory()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	bool	thrown = false;
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	failAllocations(true);
	try
	{
		w.handler.handleDisconnect(bob);
	}
	catch (const std::bad_alloc&)
	{
		thrown = true;
	}
	failAllocations(false);
	CHECK(thrown);										// l'erreur remonte à Server, qui l'écrit dans son journal
	w.line(alice, "WHO #chan");							// bob n'est plus dans le canal
	CHECK_EQ(sent(alice), ":ircserv 352 alice #chan alice 127.0.0.1 ircserv alice H@ :0 Real alice\r\n"
		":ircserv 315 alice #chan :End of WHO list\r\n");
}
