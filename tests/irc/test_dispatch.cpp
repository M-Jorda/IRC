#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

// L'aiguillage : lignes ignorées, refus avant l'enregistrement, PING, commande inconnue.
void	testDispatch()
{
	World	w;
	Client&	alice = w.connect(4);

	w.line(alice, "");								// lignes ignorées en silence
	w.line(alice, "    ");
	w.line(alice, ":prefixseul");
	w.line(alice, "CAP LS 302");
	w.line(alice, "PONG ircserv");
	CHECK_EQ(sent(alice), "");

	w.line(alice, "JOIN #a");						// rien n'est permis avant l'enregistrement
	CHECK_EQ(sent(alice), ":ircserv 451 * :You have not registered\r\n");
	w.line(alice, "FOO");
	CHECK_EQ(sent(alice), ":ircserv 451 * :You have not registered\r\n");

	alice.setNick("alice");
	alice.setRegistered(true);

	w.line(alice, "PING abc");
	CHECK_EQ(sent(alice), ":ircserv PONG ircserv :abc\r\n");
	w.line(alice, "ping abc");
	CHECK_EQ(sent(alice), ":ircserv PONG ircserv :abc\r\n");
	w.line(alice, "PING");
	CHECK_EQ(sent(alice), ":ircserv 409 alice :No origin specified\r\n");
	w.line(alice, "FOO bar");
	CHECK_EQ(sent(alice), ":ircserv 421 alice FOO :Unknown command\r\n");
}
