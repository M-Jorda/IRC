#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// La raison donnée dans la commande ou, à défaut, le pseudo de celui qui expulse.
static std::string	kickReason(const Client& client, const std::vector<std::string>& params)
{
	if (params.size() > 2)
		return params[2];
	return client.getNick();
}

// KICK <canal> <pseudo> [:<raison>] : un opérateur expulse un membre.
// Tous les membres voient le KICK, la victime comprise : c'est ainsi que son client
// IRC apprend qu'elle n'est plus dans le canal.
void	CommandHandler::cmdKick(Client& client, const Message& msg)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (params.size() < 2)
	{
		reply(client, ERR_NEEDMOREPARAMS, "KICK :Not enough parameters");
		return;
	}
	Channel*	channel = findChannel(params[0]);
	Client*		target = findRegistered(params[1]);

	if (channel == NULL)
		reply(client, ERR_NOSUCHCHANNEL, params[0] + " :No such channel");
	else if (!channel->isMember(&client))
		reply(client, ERR_NOTONCHANNEL, channel->getName() + " :You're not on that channel");
	else if (!channel->isOperator(&client))
		reply(client, ERR_CHANOPRIVSNEEDED, channel->getName() + " :You're not channel operator");
	else if (target == NULL)
		reply(client, ERR_NOSUCHNICK, params[1] + " :No such nick/channel");
	else if (!channel->isMember(target))
		reply(client, ERR_USERNOTINCHANNEL, target->getNick() + " " + channel->getName()
			+ " :They aren't on that channel");
	else
	{
		channel->broadcast(":" + prefix(client) + " KICK " + channel->getName() + " "
			+ target->getNick() + " :" + kickReason(client, params) + "\r\n", NULL);
		channel->remove(target);
		eraseIfEmpty(params[0]);	// channel n'est plus utilisable après cette ligne
	}
}
