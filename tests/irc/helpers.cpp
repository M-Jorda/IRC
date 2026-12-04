#include "helpers.hpp"

#include <cstdlib>
#include <new>

static bool	g_failAllocations = false;

void	failAllocations(bool on)
{
	g_failAllocations = on;
}

// Remplace le new du programme de test (std::string, std::set... passent tous par lui),
// pour pouvoir le faire échouer sur commande. Le delete assorti rend la mémoire à free.
void*	operator new(std::size_t size) throw (std::bad_alloc)
{
	void*	memory = NULL;

	if (!g_failAllocations)
		memory = std::malloc(size > 0 ? size : 1);
	if (memory == NULL)
		throw std::bad_alloc();
	return memory;
}

void	operator delete(void* memory) throw ()
{
	std::free(memory);
}

// Seul endroit qui lit le buffer d'envoi : getOutput et consumeOutput sont réservés à Server,
// le code de src/irc/ ne les appelle jamais.
std::string	sent(Client& client)
{
	std::string	out = client.getOutput();

	client.consumeOutput(out.size());
	return out;
}

// server est déclaré avant handler dans la classe : il est donc construit en premier.
World::World()
	: server(6667, "secret"), handler(server)
{
}

Client&	World::connect(int fd)
{
	return server.addClient(fd, "127.0.0.1");
}

Client&	World::login(int fd, const std::string& nick)
{
	Client&	client = connect(fd);

	line(client, "PASS secret");
	line(client, "NICK " + nick);
	line(client, "USER " + nick + " 0 * :Real " + nick);
	sent(client);
	return client;
}

void	World::line(Client& client, const std::string& text)
{
	handler.handleLine(client, text);
}

void	World::clear()
{
	std::map<int, Client>&	clients = server.getClients();

	for (std::map<int, Client>::iterator it = clients.begin(); it != clients.end(); ++it)
		sent(it->second);
}

// Ce que fait le vrai Server quand un client part : il prévient la logique IRC,
// puis détruit la fiche. Après cet appel, client n'existe plus.
void	World::drop(Client& client)
{
	int	fd = client.getFd();

	handler.handleDisconnect(client);
	server.removeClient(fd);
}
