#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"

// JOIN <canal>{,<canal>} [<clé>{,<clé>}] : entrer dans un ou plusieurs canaux.
// La clé de rang i va avec le canal de rang i.
void	CommandHandler::cmdJoin(Client& client, const Message& msg)
{
	if (msg.getParams().empty())
	{
		reply(client, ERR_NEEDMOREPARAMS, "JOIN :Not enough parameters");
		return;
	}
	std::vector<std::string>	names = splitList(msg.getParams()[0]);
	std::vector<std::string>	keys;

	if (msg.getParams().size() > 1)
		keys = splitList(msg.getParams()[1]);
	for (std::size_t i = 0; i < names.size(); ++i)
	{
		std::string	key;

		if (i < keys.size())
			key = keys[i];
		joinChannel(client, names[i], key);
	}
}

// Fait entrer le client dans un canal. Un canal qui n'existe pas est créé,
// et celui qui le crée en devient l'opérateur.
void	CommandHandler::joinChannel(Client& client, const std::string& name, const std::string& key)
{
	if (!isValidChannelName(name))
	{
		reply(client, ERR_NOSUCHCHANNEL, name + " :No such channel");
		return;
	}
	Channel*	channel = findChannel(name);
	bool		isNew = (channel == NULL);

	if (isNew)
	{
		channel = &_channels[toLower(name)];	// operator[] crée l'entrée ; clé en minuscules
		*channel = Channel(name);				// le nom affiché garde la casse du créateur
	}
	// Canal existant : rien à faire si on y est déjà, et ses modes peuvent refuser l'entrée.
	else if (channel->isMember(&client) || !canJoin(client, *channel, key))
		return;
	channel->addMember(&client);
	if (isNew)
		channel->addOperator(&client);
	// Tous les membres, l'arrivant compris, voient le JOIN ; lui reçoit en plus
	// le sujet (s'il y en a un) et la liste des membres.
	channel->broadcast(":" + prefix(client) + " JOIN " + channel->getName() + "\r\n", NULL);
	if (!channel->getTopic().empty())
		reply(client, RPL_TOPIC, channel->getName() + " :" + channel->getTopic());
	sendNames(client, *channel);
}

// Les modes qui filtrent l'entrée, dans l'ordre : +i (invitation), +k (clé), +l (limite).
// Si l'un d'eux refuse le client, il reçoit l'erreur correspondante et on renvoie false.
bool	CommandHandler::canJoin(Client& client, const Channel& channel, const std::string& key)
{
	if (channel.isInviteOnly() && !channel.isInvited(&client))
	{
		reply(client, ERR_INVITEONLYCHAN, channel.getName() + " :Cannot join channel (+i)");
		return false;
	}
	if (!channel.getKey().empty() && channel.getKey() != key)
	{
		reply(client, ERR_BADCHANNELKEY, channel.getName() + " :Cannot join channel (+k)");
		return false;
	}
	if (channel.getLimit() > 0 && channel.memberCount() >= channel.getLimit())
	{
		reply(client, ERR_CHANNELISFULL, channel.getName() + " :Cannot join channel (+l)");
		return false;
	}
	return true;
}

// La liste des membres : un 353 avec les pseudos, puis un 366 qui marque la fin.
void	CommandHandler::sendNames(Client& client, const Channel& channel)
{
	reply(client, RPL_NAMREPLY, "= " + channel.getName() + " :" + channel.namesList());
	reply(client, RPL_ENDOFNAMES, channel.getName() + " :End of /NAMES list");
}
