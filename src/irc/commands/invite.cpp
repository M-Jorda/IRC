#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// INVITE <pseudo> <canal> : un membre du canal y invite quelqu'un.
// Sur un canal +i, l'invitation est rangée dans le Channel et sert une fois, pour entrer.
// Sur un canal ouvert, ce n'est qu'un message : rien n'est retenu, sinon l'invitation
// d'un simple membre deviendrait un laissez-passer le jour où le canal passe +i.
void	CommandHandler::cmdInvite(Client& client, const Message& msg)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (params.size() < 2)
	{
		reply(client, ERR_NEEDMOREPARAMS, "INVITE :Not enough parameters");
		return;
	}
	Client*		target = findRegistered(params[0]);
	Channel*	channel = findChannel(params[1]);

	if (target == NULL)
		reply(client, ERR_NOSUCHNICK, params[0] + " :No such nick/channel");
	else if (channel == NULL)
		reply(client, ERR_NOSUCHCHANNEL, params[1] + " :No such channel");
	else if (!channel->isMember(&client))
		reply(client, ERR_NOTONCHANNEL, channel->getName() + " :You're not on that channel");
	// Mode +i : l'invitation ouvre la porte du canal, seul un opérateur peut la donner.
	else if (channel->isInviteOnly() && !channel->isOperator(&client))
		reply(client, ERR_CHANOPRIVSNEEDED, channel->getName() + " :You're not channel operator");
	else if (channel->isMember(target))
		reply(client, ERR_USERONCHANNEL, target->getNick() + " " + channel->getName() + " :is already on channel");
	else
	{
		if (channel->isInviteOnly())
			channel->addInvited(target);
		reply(client, RPL_INVITING, target->getNick() + " " + channel->getName());
		target->queue(":" + prefix(client) + " INVITE " + target->getNick() + " :" + channel->getName() + "\r\n");
	}
}
