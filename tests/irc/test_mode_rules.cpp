#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// Une invitation donnée par un simple membre, avant que le canal passe +i,
// ne doit pas servir de laissez-passer une fois le canal fermé.
static void	testInvitationBeforeInviteOnly()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	w.line(bob, "INVITE carol #chan");					// bob n'est pas opérateur ; pas de +i : permis
	CHECK_EQ(sent(bob), ":ircserv 341 bob carol #chan\r\n");
	w.line(alice, "MODE #chan +i");
	w.clear();
	w.line(carol, "JOIN #chan");
	CHECK_EQ(sent(carol), ":ircserv 473 carol #chan :Cannot join channel (+i)\r\n");
}

// Les modes sont respectés : +i, +k et +l filtrent l'entrée, +t protège le sujet.
void	testModeRules()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");

	w.line(alice, "MODE #chan +i");						// +i : sur invitation
	w.clear();
	w.line(carol, "JOIN #chan");
	CHECK_EQ(sent(carol), ":ircserv 473 carol #chan :Cannot join channel (+i)\r\n");
	w.line(bob, "INVITE carol #chan");					// sur un canal +i, seul un opérateur invite
	CHECK_EQ(sent(bob), ":ircserv 482 bob #chan :You're not channel operator\r\n");
	w.line(alice, "INVITE carol #chan");
	w.clear();
	w.line(carol, "JOIN #chan");
	CHECK_EQ(sent(alice), ":carol!carol@127.0.0.1 JOIN #chan\r\n");
	w.line(carol, "PART #chan");						// l'invitation ne sert qu'une fois
	w.clear();
	w.line(carol, "JOIN #chan");
	CHECK_EQ(sent(carol), ":ircserv 473 carol #chan :Cannot join channel (+i)\r\n");

	w.line(alice, "MODE #chan -i+k pw");				// +k : clé
	w.clear();
	w.line(carol, "JOIN #chan");
	CHECK_EQ(sent(carol), ":ircserv 475 carol #chan :Cannot join channel (+k)\r\n");
	w.line(carol, "JOIN #chan wrong");
	CHECK_EQ(sent(carol), ":ircserv 475 carol #chan :Cannot join channel (+k)\r\n");

	w.line(carol, "JOIN #open,#chan ,pw");				// la clé de rang 2 va au canal de rang 2
	CHECK_EQ(sent(alice), ":carol!carol@127.0.0.1 JOIN #chan\r\n");
	w.line(carol, "PART #open,#chan");
	w.clear();
	w.line(carol, "JOIN #open,,#chan x,,pw");			// un canal vide dans la liste garde son rang
	CHECK_EQ(sent(alice), ":carol!carol@127.0.0.1 JOIN #chan\r\n");
	w.line(carol, "PART #open,#chan");

	w.line(alice, "MODE #chan +l 2");					// +l : limite, vérifiée après la clé
	w.clear();
	w.line(carol, "JOIN #chan pw");
	CHECK_EQ(sent(carol), ":ircserv 471 carol #chan :Cannot join channel (+l)\r\n");
	w.line(alice, "MODE #chan -l");
	w.clear();
	w.line(carol, "JOIN #chan pw");
	CHECK_EQ(sent(alice), ":carol!carol@127.0.0.1 JOIN #chan\r\n");

	w.line(alice, "MODE #chan +t");						// +t : sujet réservé aux opérateurs
	w.clear();
	w.line(bob, "TOPIC #chan :x");
	CHECK_EQ(sent(bob), ":ircserv 482 bob #chan :You're not channel operator\r\n");
	w.line(bob, "TOPIC #chan");							// lire reste permis
	CHECK_EQ(sent(bob), ":ircserv 331 bob #chan :No topic is set\r\n");
	w.line(alice, "TOPIC #chan :ok");
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 TOPIC #chan :ok\r\n");

	testInvitationBeforeInviteOnly();
}
