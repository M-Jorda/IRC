#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"

// PART <canal>{,<canal>} [:<raison>] : sortir d'un ou plusieurs canaux.
// Tous les membres voient le PART, celui qui part compris.
void	CommandHandler::cmdPart(Client& client, const Message& msg)
{
	std::vector<std::string>	names;
	std::string					reason;

	if (!msg.getParams().empty())
		names = splitList(msg.getParams()[0]);
	// Pas de paramètre, ou une liste sans aucun canal (",").
	if (names.empty())
	{
		reply(client, ERR_NEEDMOREPARAMS, "PART :Not enough parameters");
		return;
	}
	if (msg.getParams().size() > 1)
		reason = " :" + msg.getParams()[1];
	for (std::size_t i = 0; i < names.size(); ++i)
	{
		Channel*	channel = findChannel(names[i]);

		if (channel == NULL)
			reply(client, ERR_NOSUCHCHANNEL, names[i] + " :No such channel");
		else if (!channel->isMember(&client))
			reply(client, ERR_NOTONCHANNEL, channel->getName() + " :You're not on that channel");
		else
		{
			channel->broadcast(":" + prefix(client) + " PART " + channel->getName() + reason + "\r\n", NULL);
			channel->remove(&client);
			eraseIfEmpty(names[i]);		// channel n'est plus utilisable après cette ligne
		}
	}
}
