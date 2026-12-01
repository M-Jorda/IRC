#include "irc/CommandHandler.hpp"

#include "network/Client.hpp"
#include "network/Server.hpp"

// QUIT [:<raison>] : quitter le serveur. Permis même avant l'enregistrement.
void	CommandHandler::cmdQuit(Client& client, const Message& msg)
{
	std::string	text = "Client Quit";

	if (!msg.getParams().empty())
		text = "Quit: " + msg.getParams()[0];
	leaveAllChannels(client, text);
	client.queue("ERROR :Closing Link: " + client.getHost() + " (" + text + ")\r\n");
	// Toujours en dernier : après disconnect, on ne touche plus au client.
	_server.disconnect(client);
}
