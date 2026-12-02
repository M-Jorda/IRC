#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <vector>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"

// PRIVMSG <cible>{,<cible>} :<texte> : chaque cible est un pseudo ou un canal.
void	CommandHandler::cmdPrivmsg(Client& client, const Message& msg)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (params.empty())
	{
		reply(client, ERR_NORECIPIENT, ":No recipient given (PRIVMSG)");
		return;
	}
	if (params.size() < 2 || params[1].empty())
	{
		reply(client, ERR_NOTEXTTOSEND, ":No text to send");
		return;
	}
	std::vector<std::string>	targets = splitList(params[0]);

	for (std::size_t i = 0; i < targets.size(); ++i)
		sendPrivmsg(client, targets[i], params[1]);
}

// Vers un canal : il faut en être membre, et tous le reçoivent sauf l'expéditeur
// (son client IRC affiche déjà ce qu'il vient de taper).
// Vers un pseudo : seul ce client le reçoit.
void	CommandHandler::sendPrivmsg(Client& from, const std::string& target, const std::string& text)
{
	const std::string	start = ":" + prefix(from) + " PRIVMSG ";

	if (target[0] == '#')
	{
		Channel*	channel = findChannel(target);

		if (channel == NULL)
			reply(from, ERR_NOSUCHCHANNEL, target + " :No such channel");
		else if (!channel->isMember(&from))
			reply(from, ERR_CANNOTSENDTOCHAN, channel->getName() + " :Cannot send to channel");
		else
			channel->broadcast(start + channel->getName() + " :" + text + "\r\n", &from);
		return;
	}
	Client*	to = findClient(target);

	// Un client qui n'a pas fini de s'enregistrer n'a pas encore prouvé qu'il connaît
	// le mot de passe : pour les autres, il n'existe pas.
	if (to == NULL || !to->isRegistered())
		reply(from, ERR_NOSUCHNICK, target + " :No such nick/channel");
	else
		to->queue(start + target + " :" + text + "\r\n");
}
