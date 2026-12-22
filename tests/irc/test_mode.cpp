#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// MODE : lire les modes d'un canal, ou les changer (i, t, k, o, l).
void	testMode()
{
	{	// lecture, et requêtes automatiques d'irssi
		World	w;
		Client&	alice = w.login(4, "alice");
		w.line(alice, "JOIN #chan");
		w.clear();
		w.line(alice, "MODE #chan");
		CHECK_EQ(sent(alice), ":ircserv 324 alice #chan +\r\n");
		w.line(alice, "MODE #chan b");						// liste des bans : toujours vide
		CHECK_EQ(sent(alice), ":ircserv 368 alice #chan :End of channel ban list\r\n");
		w.line(alice, "MODE alice +i");						// mode utilisateur : ignoré
		CHECK_EQ(sent(alice), "");
	}
	{	// changements
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		Client&	carol = w.login(6, "carol");
		w.line(alice, "JOIN #chan");
		w.line(bob, "JOIN #chan");
		w.clear();

		w.line(alice, "MODE #chan +it");
		CHECK_EQ(sent(alice), ":alice!alice@127.0.0.1 MODE #chan +it\r\n");
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 MODE #chan +it\r\n");
		w.line(alice, "MODE #chan +kl pw 5");
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 MODE #chan +kl pw 5\r\n");
		w.clear();
		w.line(bob, "MODE #chan");							// un membre voit la clé
		CHECK_EQ(sent(bob), ":ircserv 324 bob #chan +itkl pw 5\r\n");
		w.line(carol, "MODE #chan");						// pas un non-membre
		CHECK_EQ(sent(carol), ":ircserv 324 carol #chan +itkl * 5\r\n");

		w.line(alice, "MODE #chan -i+o bob");				// signes mélangés
		CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 MODE #chan -i+o bob\r\n");
		w.clear();
		w.line(bob, "MODE #chan -o alice");					// bob est maintenant opérateur
		CHECK_EQ(sent(alice), ":bob!bob@127.0.0.1 MODE #chan -o alice\r\n");
		w.clear();
		w.line(bob, "MODE #chan -tkl");
		CHECK_EQ(sent(alice), ":bob!bob@127.0.0.1 MODE #chan -tkl *\r\n");
		w.clear();
		w.line(bob, "MODE #chan");
		CHECK_EQ(sent(bob), ":ircserv 324 bob #chan +\r\n");
	}
	{	// refus et paramètres absurdes : aucun changement
		World	w;
		Client&	alice = w.login(4, "alice");
		Client&	bob = w.login(5, "bob");
		Client&	carol = w.login(6, "carol");
		w.line(alice, "JOIN #chan");
		w.line(bob, "JOIN #chan");
		w.clear();

		w.line(alice, "MODE");
		CHECK_EQ(sent(alice), ":ircserv 461 alice MODE :Not enough parameters\r\n");
		w.line(alice, "MODE #nope +i");
		CHECK_EQ(sent(alice), ":ircserv 403 alice #nope :No such channel\r\n");
		w.line(carol, "MODE #chan +i");
		CHECK_EQ(sent(carol), ":ircserv 442 carol #chan :You're not on that channel\r\n");
		w.line(bob, "MODE #chan +i");
		CHECK_EQ(sent(bob), ":ircserv 482 bob #chan :You're not channel operator\r\n");

		w.line(alice, "MODE #chan +x");
		CHECK_EQ(sent(alice), ":ircserv 472 alice x :is unknown mode char to me\r\n");
		w.line(alice, "MODE #chan +k");
		CHECK_EQ(sent(alice), ":ircserv 461 alice MODE :Not enough parameters\r\n");
		w.line(alice, "MODE #chan +o");
		CHECK_EQ(sent(alice), ":ircserv 461 alice MODE :Not enough parameters\r\n");
		w.line(alice, "MODE #chan +l");
		CHECK_EQ(sent(alice), ":ircserv 461 alice MODE :Not enough parameters\r\n");
		w.line(alice, "MODE #chan +o ghost");
		CHECK_EQ(sent(alice), ":ircserv 401 alice ghost :No such nick/channel\r\n");
		w.line(alice, "MODE #chan +o carol");
		CHECK_EQ(sent(alice), ":ircserv 441 alice carol #chan :They aren't on that channel\r\n");
		Client&	dave = w.connect(7);						// a un pseudo, mais n'est pas enregistré
		w.line(dave, "NICK dave");
		w.line(alice, "MODE #chan +o dave");
		CHECK_EQ(sent(alice), ":ircserv 401 alice dave :No such nick/channel\r\n");

		w.line(alice, "MODE #chan +l abc");					// ignorés en silence
		w.line(alice, "MODE #chan +l 0");
		w.line(alice, "MODE #chan +l 123456");
		w.line(alice, "MODE #chan +k :a b");
		w.line(alice, "MODE #chan +k ::x");					// une clé en ':' casserait l'affichage des modes
		w.line(alice, "MODE #chan +l 007");					// un nombre ne commence pas par 0
		w.line(alice, "MODE #chan +");
		w.line(alice, "MODE :");							// cible vide
		CHECK_EQ(sent(alice), "");
		CHECK_EQ(sent(bob), "");

		w.line(alice, "MODE #chan");						// rien n'a changé
		CHECK_EQ(sent(alice), ":ircserv 324 alice #chan +\r\n");

		w.line(alice, "MODE #chan +ix");					// le bon est appliqué, le mauvais signalé
		CHECK_EQ(sent(alice), ":ircserv 472 alice x :is unknown mode char to me\r\n"
			":alice!alice@127.0.0.1 MODE #chan +i\r\n");
	}
}
