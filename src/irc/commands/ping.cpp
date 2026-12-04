#include "irc/CommandHandler.hpp"

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// PING <jeton> : le client vérifie que le serveur est toujours là.
// On lui renvoie son jeton dans un PONG.
void	CommandHandler::cmdPing(Client& client, const Message& msg)
{
	if (msg.getParams().empty())
	{
		reply(client, ERR_NOORIGIN, ":No origin specified");
		return;
	}
	client.queue(std::string(":") + SERVER_NAME + " PONG " + SERVER_NAME
		+ " :" + msg.getParams()[0] + "\r\n");
}
