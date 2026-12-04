#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <set>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"

// Envoie la même ligne au client et à ceux qui partagent un canal avec lui.
static void	announce(Client& client, const std::set<Client*>& peers, const std::string& line)
{
	client.queue(line);
	for (std::set<Client*>::const_iterator it = peers.begin(); it != peers.end(); ++it)
		(*it)->queue(line);
}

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
	// Pris par un AUTRE client enregistré : changer la casse de son propre pseudo reste permis.
	// Un client pas encore enregistré ne réserve rien : voir tryRegister.
	Client*	owner = findRegistered(nick);
	if (owner != NULL && owner != &client)
	{
		reply(client, ERR_NICKNAMEINUSE, nick + " :Nickname is already in use");
		return;
	}
	// Un client enregistré voit son changement, sous son ancien pseudo, comme ses voisins.
	if (client.isRegistered())
		announce(client, peersOf(client), ":" + prefix(client) + " NICK :" + nick + "\r\n");
	client.setNick(nick);
	tryRegister(client);	// sans effet s'il est déjà enregistré
}
