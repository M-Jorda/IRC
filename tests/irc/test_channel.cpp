#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

#include <cstddef>

#include "irc/Channel.hpp"
#include "network/Client.hpp"

// Channel : membres, opérateurs, invités, diffusion et affichage des modes.
void	testChannel()
{
	Client	alice(4, "127.0.0.1");
	Client	bob(5, "127.0.0.1");
	Client	carol(6, "127.0.0.1");
	alice.setNick("alice");
	bob.setNick("bob");
	carol.setNick("carol");

	Channel	chan("#Chan");
	CHECK_EQ(chan.getName(), "#Chan");
	CHECK(chan.isEmpty());
	CHECK_EQ(chan.modeString(true), "+");

	chan.addMember(&alice);
	chan.addOperator(&alice);
	chan.addMember(&bob);
	chan.addMember(&bob);									// deux fois : sans effet
	CHECK(chan.memberCount() == 2);
	CHECK(chan.isMember(&alice) && chan.isOperator(&alice));
	CHECK(chan.isMember(&bob) && !chan.isOperator(&bob));
	CHECK(!chan.isMember(&carol));
	CHECK_EQ(chan.namesList(0, 10), "@alice bob");
	CHECK_EQ(chan.namesList(0, 1), "@alice");				// un morceau de la liste : 1 membre dès le rang 0
	CHECK_EQ(chan.namesList(1, 10), "bob");					// à partir du rang 1
	CHECK_EQ(chan.namesList(2, 10), "");

	chan.broadcast("hi\r\n", &alice);						// à tous sauf alice
	CHECK_EQ(sent(alice), "");
	CHECK_EQ(sent(bob), "hi\r\n");
	chan.broadcast("yo\r\n", NULL);							// à tous
	CHECK_EQ(sent(alice), "yo\r\n");
	CHECK_EQ(sent(bob), "yo\r\n");

	chan.addInvited(&carol);
	CHECK(chan.isInvited(&carol));
	chan.addMember(&carol);									// l'invitation est consommée
	CHECK(!chan.isInvited(&carol));
	chan.remove(&carol);
	chan.addInvited(&carol);
	chan.remove(&carol);									// remove efface aussi l'invitation
	CHECK(!chan.isInvited(&carol));

	chan.setInviteOnly(true);
	chan.setTopicRestricted(true);
	CHECK_EQ(chan.modeString(true), "+it");
	chan.setKey("pw");
	chan.setLimit(10);
	CHECK_EQ(chan.modeString(true), "+itkl pw 10");
	CHECK_EQ(chan.modeString(false), "+itkl * 10");

	Channel	copy(chan);										// forme canonique
	CHECK(copy.isOperator(&alice) && copy.memberCount() == 2);

	chan.remove(&alice);
	CHECK(!chan.isMember(&alice) && !chan.isOperator(&alice));
	chan.remove(&bob);
	CHECK(chan.isEmpty());
}
