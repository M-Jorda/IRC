#ifndef COMMANDHANDLER_HPP
#define COMMANDHANDLER_HPP

#include <string>

class Server;
class Client;

// BOUCHON de la moitié A, pour tester le réseau sans la logique IRC.
// La moitié B remplace ce fichier et CommandHandler.cpp par sa vraie classe (B-1),
// en gardant ces signatures : c'est tout ce que Server appelle.
class CommandHandler
{
public:
	explicit CommandHandler(Server& server);
	~CommandHandler();

	// A → B : une ligne complète reçue de c, sans "\r\n" (jamais vide).
	void	handleLine(Client& c, const std::string& line);
	// A → B : c va être détruit (quelle que soit la raison), il est encore valide (B-3).
	void	handleDisconnect(Client& c);

private:
	Server&	_server;

	CommandHandler(const CommandHandler& other);
	CommandHandler&	operator=(const CommandHandler& other);
};

#endif
