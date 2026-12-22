#include "helpers.hpp"
#include "test.hpp"
#include "tests.hpp"

#include "network/Client.hpp"
#include "network/Server.hpp"

// Le banc lui-même : le faux serveur range bien les clients, sent() lit bien leur file.
void	testFakeServer()
{
	Server	server(6667, "secret");
	Client&	alice = server.addClient(4, "127.0.0.1");

	CHECK_EQ(server.getPassword(), "secret");
	CHECK(alice.getFd() == 4);
	CHECK_EQ(alice.getHost(), "127.0.0.1");
	CHECK(&server.getClients().find(4)->second == &alice);

	alice.queue("x\r\n");
	alice.queue("y\r\n");
	CHECK_EQ(sent(alice), "x\r\ny\r\n");
	CHECK_EQ(sent(alice), "");

	alice.queue(std::string(510, 'x') + "\r\n");		// 512 octets : la limite d'une ligne IRC
	CHECK_EQ(sent(alice), std::string(510, 'x') + "\r\n");
	alice.queue(std::string(600, 'x') + "\r\n");		// au-delà : coupée, et toujours terminée
	CHECK_EQ(sent(alice), std::string(510, 'x') + "\r\n");

	CHECK(!server.wasDisconnected(4));
	server.disconnect(alice);
	CHECK(server.wasDisconnected(4));
}

static void	checkAlice(const Client& client)
{
	CHECK_EQ(client.getNick(), "alice");
	CHECK_EQ(client.getUser(), "al");
	CHECK_EQ(client.getRealname(), "Alice A");
	CHECK(client.isPassOk());
	CHECK(client.isRegistered());
}

// Les champs de la moitié B dans Client : vides au départ, et conservés par la copie.
void	testClientFields()
{
	Client	alice(4, "127.0.0.1");

	CHECK_EQ(alice.getNick(), "");						// un nouveau client n'a rien
	CHECK_EQ(alice.getUser(), "");
	CHECK_EQ(alice.getRealname(), "");
	CHECK(!alice.isPassOk());
	CHECK(!alice.isRegistered());

	alice.setNick("alice");
	alice.setUser("al");
	alice.setRealname("Alice A");
	alice.setPassOk(true);
	alice.setRegistered(true);
	checkAlice(alice);

	Client	copy(alice);								// la copie emporte les champs de B
	checkAlice(copy);

	Client	assigned;
	assigned = alice;									// l'affectation aussi
	checkAlice(assigned);
}
