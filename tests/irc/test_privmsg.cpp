#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// PRIVMSG : un message vers un client, ou vers tous les membres d'un canal.
void	testPrivmsg()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(bob, "JOIN #chan");
	w.clear();

	w.line(alice, "PRIVMSG bob :hello you");			// vers un client
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 PRIVMSG bob :hello you\r\n");
	CHECK_EQ(sent(alice), "");

	w.line(alice, "PRIVMSG #chan :hi all");				// vers un canal : tous sauf l'expéditeur
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 PRIVMSG #chan :hi all\r\n");
	CHECK_EQ(sent(alice), "");
	CHECK_EQ(sent(carol), "");

	w.line(alice, "PRIVMSG carol,#chan :x");			// plusieurs cibles
	CHECK_EQ(sent(carol), ":alice!alice@127.0.0.1 PRIVMSG carol :x\r\n");
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 PRIVMSG #chan :x\r\n");

	w.line(alice, "PRIVMSG");
	CHECK_EQ(sent(alice), ":ircserv 411 alice :No recipient given (PRIVMSG)\r\n");
	w.line(alice, "PRIVMSG , :x");						// une liste sans aucune cible
	CHECK_EQ(sent(alice), ":ircserv 411 alice :No recipient given (PRIVMSG)\r\n");
	w.line(alice, "PRIVMSG bob");
	CHECK_EQ(sent(alice), ":ircserv 412 alice :No text to send\r\n");
	w.line(alice, "PRIVMSG bob :");
	CHECK_EQ(sent(alice), ":ircserv 412 alice :No text to send\r\n");
	w.line(alice, "PRIVMSG ghost :x");
	CHECK_EQ(sent(alice), ":ircserv 401 alice ghost :No such nick/channel\r\n");
	w.line(alice, "PRIVMSG #nope :x");
	CHECK_EQ(sent(alice), ":ircserv 403 alice #nope :No such channel\r\n");
	w.line(carol, "PRIVMSG #chan :x");					// pas membre
	CHECK_EQ(sent(carol), ":ircserv 404 carol #chan :Cannot send to channel\r\n");
	CHECK_EQ(sent(bob), "");

	Client&	dave = w.connect(7);						// a un pseudo, mais n'a pas donné le mot de passe
	w.line(dave, "NICK dave");
	w.line(alice, "PRIVMSG dave :secret");				// pas enregistré : il ne reçoit rien
	CHECK_EQ(sent(alice), ":ircserv 401 alice dave :No such nick/channel\r\n");
	CHECK_EQ(sent(dave), "");
}
