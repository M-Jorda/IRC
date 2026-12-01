#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// INVITE : un membre du canal invite un autre client.
void	testInvite()
{
	World	w;
	Client&	alice = w.login(4, "alice");
	Client&	bob = w.login(5, "bob");
	Client&	carol = w.login(6, "carol");
	w.line(alice, "JOIN #chan");
	w.line(carol, "JOIN #chan");
	w.clear();

	w.line(alice, "INVITE bob #chan");
	CHECK_EQ(sent(alice), ":ircserv 341 alice bob #chan\r\n");
	CHECK_EQ(sent(bob), ":alice!alice@127.0.0.1 INVITE bob :#chan\r\n");
	CHECK_EQ(sent(carol), "");

	w.line(alice, "INVITE bob");
	CHECK_EQ(sent(alice), ":ircserv 461 alice INVITE :Not enough parameters\r\n");
	w.line(alice, "INVITE ghost #chan");
	CHECK_EQ(sent(alice), ":ircserv 401 alice ghost :No such nick/channel\r\n");
	w.line(alice, "INVITE bob #nope");
	CHECK_EQ(sent(alice), ":ircserv 403 alice #nope :No such channel\r\n");
	w.line(bob, "INVITE carol #chan");					// bob n'est pas dans le canal
	CHECK_EQ(sent(bob), ":ircserv 442 bob #chan :You're not on that channel\r\n");
	w.line(alice, "INVITE carol #chan");				// carol y est déjà
	CHECK_EQ(sent(alice), ":ircserv 443 alice carol #chan :is already on channel\r\n");

	Client&	dave = w.connect(7);						// a un pseudo, mais n'est pas enregistré
	w.line(dave, "NICK dave");
	w.line(alice, "INVITE dave #chan");
	CHECK_EQ(sent(alice), ":ircserv 401 alice dave :No such nick/channel\r\n");
	CHECK_EQ(sent(dave), "");
}
