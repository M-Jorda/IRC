#include "irc/CommandHandler.hpp"

#include <cstddef>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"

// NICK <pseudo> : choisir son pseudo (avant l'enregistrement) ou en changer (après).
void	CommandHandler::cmdNick(Client& client, const Message& msg)
{
	if (msg.getParams().empty())
	{
		reply(client, ERR_NONICKNAMEGIVEN, ":No nickname given");
		return;
	}
	const std::string&	nick = msg.getParams()[0];
	if (!isValidNick(nick))
	{
		reply(client, ERR_ERRONEUSNICKNAME, nick + " :Erroneous nickname");
		return;
	}
	if (nick == client.getNick())
		return;
	// Pris par un AUTRE client : changer la casse de son propre pseudo reste permis.
	Client*	owner = findClient(nick);
	if (owner != NULL && owner != &client)
	{
		reply(client, ERR_NICKNAMEINUSE, nick + " :Nickname is already in use");
		return;
	}
	// Un client enregistré est prévenu du changement, sous son ancien pseudo.
	if (client.isRegistered())
		client.queue(":" + prefix(client) + " NICK :" + nick + "\r\n");
	client.setNick(nick);
	tryRegister(client);	// sans effet s'il est déjà enregistré
}
