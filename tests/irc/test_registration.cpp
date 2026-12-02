#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// Ce que reçoit un client qui vient de s'enregistrer : 001 à 004, puis le MOTD.
static const char* const	WELCOME_ALICE =
	":ircserv 001 alice :Welcome to the Internet Relay Network alice!alice@127.0.0.1\r\n"
	":ircserv 002 alice :Your host is ircserv, running version 1.0\r\n"
	":ircserv 003 alice :This server was created for the 42 ft_irc project\r\n"
	":ircserv 004 alice ircserv 1.0 o itkol\r\n"
	":ircserv 375 alice :- ircserv Message of the day -\r\n"
	":ircserv 372 alice :- Welcome to ircserv\r\n"
	":ircserv 376 alice :End of MOTD command\r\n";

// L'enregistrement : PASS, NICK et USER, dans n'importe quel ordre, avec le bon mot de passe.
void	testRegistration()
{
	{	// cas normal
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "PASS secret");
		w.line(alice, "NICK alice");
		CHECK_EQ(sent(alice), "");
		w.line(alice, "USER alice 0 * :Real alice");
		CHECK_EQ(sent(alice), WELCOME_ALICE);
		CHECK(alice.isRegistered());
		CHECK_EQ(alice.getRealname(), "Real alice");
		w.line(alice, "PASS secret");
		CHECK_EQ(sent(alice), ":ircserv 462 alice :Unauthorized command (already registered)\r\n");
		w.line(alice, "USER a 0 * :b");
		CHECK_EQ(sent(alice), ":ircserv 462 alice :Unauthorized command (already registered)\r\n");
	}
	{	// USER avant NICK : même résultat
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "PASS secret");
		w.line(alice, "USER alice 0 * :Real alice");
		w.line(alice, "NICK alice");
		CHECK_EQ(sent(alice), WELCOME_ALICE);
	}
	{	// mauvais mot de passe
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "PASS wrong");
		w.line(alice, "NICK alice");
		w.line(alice, "USER alice 0 * :Real alice");
		CHECK_EQ(sent(alice), ":ircserv 464 alice :Password incorrect\r\n"
			"ERROR :Closing Link: 127.0.0.1 (Bad password)\r\n");
		CHECK(!alice.isRegistered());
		CHECK(w.server.wasDisconnected(4));
	}
	{	// pas de PASS du tout
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "NICK alice");
		w.line(alice, "USER alice 0 * :Real alice");
		CHECK(w.server.wasDisconnected(4));
	}
	{	// deux PASS : le dernier compte
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "PASS wrong");
		w.line(alice, "PASS secret");
		w.line(alice, "NICK alice");
		w.line(alice, "USER alice 0 * :Real alice");
		CHECK(alice.isRegistered());
	}
	{	// paramètres manquants ou invalides
		World	w;
		Client&	alice = w.connect(4);
		w.line(alice, "PASS");
		CHECK_EQ(sent(alice), ":ircserv 461 * PASS :Not enough parameters\r\n");
		w.line(alice, "NICK");
		CHECK_EQ(sent(alice), ":ircserv 431 * :No nickname given\r\n");
		w.line(alice, "NICK 1abc");
		CHECK_EQ(sent(alice), ":ircserv 432 * 1abc :Erroneous nickname\r\n");
		w.line(alice, "USER alice 0 *");
		CHECK_EQ(sent(alice), ":ircserv 461 * USER :Not enough parameters\r\n");
		w.line(alice, "USER root@irc.42.fr 0 * :x");		// nom d'utilisateur refusé, rien n'est retenu
		CHECK_EQ(sent(alice), ":ircserv 461 * USER :Your username is not valid\r\n");
		CHECK_EQ(alice.getUser(), "");
	}
	{	// pseudo déjà pris, casse ignorée ; changement de pseudo
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.connect(5);
		w.line(bob, "NICK Alice");
		CHECK_EQ(sent(bob), ":ircserv 433 * Alice :Nickname is already in use\r\n");
		w.line(alice, "NICK alice");						// son propre pseudo : rien
		CHECK_EQ(sent(alice), "");
		w.line(alice, "NICK ALICE");						// changer la casse du sien : permis
		CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 NICK :ALICE\r\n");
		w.line(alice, "NICK ally");
		CHECK_EQ(sent(alice), ":ALICE!alice@127.0.0.1 NICK :ally\r\n");
		CHECK_EQ(alice.getNick(), "ally");
	}
}
