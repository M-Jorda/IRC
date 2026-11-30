#include "irc/CommandHandler.hpp"

#include <map>
#include <sstream>

#include "network/Client.hpp"
#include "network/Server.hpp"

// BOUCHON (voir CommandHandler.hpp) : diffuse chaque ligne à tous les clients connectés ;
// "QUIT" envoie un ERROR puis demande la déconnexion. Sert à tester la moitié A avec nc.

CommandHandler::CommandHandler(Server& server)
	: _server(server)
{
}

CommandHandler::~CommandHandler()
{
}

void	CommandHandler::handleLine(Client& c, const std::string& line)
{
	if (line == "QUIT")
	{
		c.queue("ERROR :Closing link\r\n");
		_server.disconnect(c);
		return;
	}

	std::ostringstream	msg;
	msg << "[" << c.getHost() << " fd " << c.getFd() << "] " << line << "\r\n";

	std::map<int, Client>&	clients = _server.getClients();
	for (std::map<int, Client>::iterator it = clients.begin(); it != clients.end(); ++it)
		it->second.queue(msg.str());
}

void	CommandHandler::handleDisconnect(Client& c)
{
	(void)c;
}
