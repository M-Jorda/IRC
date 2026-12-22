#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// TOPIC <canal>           : lire le sujet.
// TOPIC <canal> :<sujet>  : le changer ; un sujet vide ("TOPIC #chan :") l'efface.
void	CommandHandler::cmdTopic(Client& client, const Message& msg)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (params.empty())
	{
		reply(client, ERR_NEEDMOREPARAMS, "TOPIC :Not enough parameters");
		return;
	}
	Channel*	channel = findChannel(params[0]);

	if (channel == NULL)
		reply(client, ERR_NOSUCHCHANNEL, params[0] + " :No such channel");
	else if (!channel->isMember(&client))
		reply(client, ERR_NOTONCHANNEL, channel->getName() + " :You're not on that channel");
	// Mode +t : lire le sujet reste permis à tous, le changer est réservé aux opérateurs.
	else if (params.size() > 1 && channel->isTopicRestricted() && !channel->isOperator(&client))
		reply(client, ERR_CHANOPRIVSNEEDED, channel->getName() + " :You're not channel operator");
	else if (params.size() > 1)
	{
		channel->setTopic(params[1]);
		channel->broadcast(":" + prefix(client) + " TOPIC " + channel->getName() + " :" + params[1] + "\r\n", NULL);
	}
	else if (channel->getTopic().empty())
		reply(client, RPL_NOTOPIC, channel->getName() + " :No topic is set");
	else
		reply(client, RPL_TOPIC, channel->getName() + " :" + channel->getTopic());
}
