#include "irc/CommandHandler.hpp"

#include "irc/Replies.hpp"
#include "network/Client.hpp"
#include "network/Server.hpp"

CommandHandler::CommandHandler(Server& server)
	: _server(server), _channels()
{
}

CommandHandler::~CommandHandler()
{
}

// Le point d'entrée : une ligne reçue devient un Message, puis on choisit quoi en faire.
void	CommandHandler::handleLine(Client& client, const std::string& line)
{
	Message				msg(line);
	const std::string&	command = msg.getCommand();

	// Rien à répondre : ligne sans commande, négociation d'irssi (CAP), réponse à un PING (PONG).
	if (command.empty() || command == "CAP" || command == "PONG")
		return;
	// Tout le reste demande d'être enregistré (PASS + NICK + USER acceptés).
	if (!client.isRegistered())
	{
		reply(client, ERR_NOTREGISTERED, ":You have not registered");
		return;
	}
	dispatchRegistered(client, msg);
}

// Les commandes réservées aux clients enregistrés : une simple suite de if.
void	CommandHandler::dispatchRegistered(Client& client, const Message& msg)
{
	const std::string&	command = msg.getCommand();

	if (command == "PING")
		cmdPing(client, msg);
	else
		reply(client, ERR_UNKNOWNCOMMAND, command + " :Unknown command");
}

void	CommandHandler::handleDisconnect(Client& client)
{
	(void)client;
}

// Une réponse numérique : ":ircserv <code> <pseudo> <texte>". Sans pseudo, on met "*".
void	CommandHandler::reply(Client& client, const std::string& code, const std::string& text) const
{
	std::string	nick = client.getNick();

	if (nick.empty())
		nick = "*";
	client.queue(std::string(":") + SERVER_NAME + " " + code + " " + nick + " " + text + "\r\n");
}
