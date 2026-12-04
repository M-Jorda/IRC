#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// WHO <canal> : la liste détaillée des membres d'un canal.
// Le sujet ne cite pas cette commande, mais irssi l'envoie après chaque JOIN :
// sans réponse, le client de référence afficherait une erreur.
void	CommandHandler::cmdWho(Client& client, const Message& msg)
{
	std::string	target = "*";
	Channel*	channel = NULL;

	if (!msg.getParams().empty())
	{
		target = msg.getParams()[0];
		channel = findChannel(target);
	}
	if (channel != NULL)
	{
		const std::vector<Client*>&	members = channel->getMembers();

		for (std::size_t i = 0; i < members.size(); ++i)
		{
			std::string	flags = "H";	// H = présent ; @ = opérateur du canal

			if (channel->isOperator(members[i]))
				flags += '@';
			reply(client, RPL_WHOREPLY, channel->getName() + " " + members[i]->getUser() + " "
				+ members[i]->getHost() + " " + SERVER_NAME + " " + members[i]->getNick()
				+ " " + flags + " :0 " + members[i]->getRealname());
		}
	}
	// Toujours terminer par 315, même pour une cible inconnue : c'est ce qu'irssi attend.
	reply(client, RPL_ENDOFWHO, target + " :End of WHO list");
}
