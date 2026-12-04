#ifndef HELPERS_HPP
#define HELPERS_HPP

#include <string>

#include "irc/CommandHandler.hpp"
#include "network/Client.hpp"
#include "network/Server.hpp"

// Renvoie ce qui a été mis en file pour ce client, puis vide la file.
std::string	sent(Client& client);

// Fait échouer (true) ou non (false) toutes les allocations de mémoire : chaque new lève
// std::bad_alloc, comme sur une machine à court de mémoire.
void		failAllocations(bool on);

// Un serveur factice (mot de passe "secret") et son CommandHandler.
class World
{
public:
	World();

	Client&	connect(int fd);								// nouveau client, host "127.0.0.1", non enregistré
	Client&	login(int fd, const std::string& nick);			// connect + PASS/NICK/USER, puis vide sa file
	void	line(Client& client, const std::string& text);	// handler.handleLine(client, text)
	void	clear();										// vide la file de tous les clients
	void	drop(Client& client);							// départ complet : handleDisconnect, puis la fiche est détruite

	Server			server;
	CommandHandler	handler;
};

#endif
