#include "irc/CommandHandler.hpp"

#include <cstddef>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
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
	// Toujours permises : c'est avec ces commandes qu'on s'enregistre.
	if (command == "PASS")
		cmdPass(client, msg);
	else if (command == "NICK")
		cmdNick(client, msg);
	else if (command == "USER")
		cmdUser(client, msg);
	// Tout le reste demande d'être enregistré (PASS + NICK + USER acceptés).
	else if (!client.isRegistered())
		reply(client, ERR_NOTREGISTERED, ":You have not registered");
	else
		dispatchRegistered(client, msg);
}

// Les commandes réservées aux clients enregistrés : une simple suite de if.
void	CommandHandler::dispatchRegistered(Client& client, const Message& msg)
{
	const std::string&	command = msg.getCommand();

	if (command == "PING")
		cmdPing(client, msg);
	else if (command == "JOIN")
		cmdJoin(client, msg);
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

// Le préfixe d'un message relayé : il dit aux autres clients de qui vient le message.
std::string	CommandHandler::prefix(const Client& client) const
{
	return client.getNick() + "!" + client.getUser() + "@" + client.getHost();
}

// Cherche un client par son pseudo, sans tenir compte de la casse. NULL s'il n'existe pas.
// Les clients qui n'ont pas encore de pseudo sont ignorés.
Client*	CommandHandler::findClient(const std::string& nick)
{
	std::map<int, Client>&	clients = _server.getClients();
	const std::string		wanted = toLower(nick);

	for (std::map<int, Client>::iterator it = clients.begin(); it != clients.end(); ++it)
	{
		const std::string&	current = it->second.getNick();

		if (!current.empty() && toLower(current) == wanted)
			return &it->second;
	}
	return NULL;
}

// Cherche un canal par son nom, sans tenir compte de la casse. NULL s'il n'existe pas.
Channel*	CommandHandler::findChannel(const std::string& name)
{
	std::map<std::string, Channel>::iterator	it = _channels.find(toLower(name));

	if (it == _channels.end())
		return NULL;
	return &it->second;
}
