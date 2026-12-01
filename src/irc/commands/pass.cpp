#include "irc/CommandHandler.hpp"

#include "irc/Replies.hpp"
#include "network/Client.hpp"
#include "network/Server.hpp"

// PASS <mot de passe> : première étape de l'enregistrement.
// On retient seulement si le mot de passe est le bon. La sanction tombe dans tryRegister,
// quand NICK et USER sont arrivés : un deuxième PASS peut donc corriger le premier.
void	CommandHandler::cmdPass(Client& client, const Message& msg)
{
	if (msg.getParams().empty())
	{
		reply(client, ERR_NEEDMOREPARAMS, "PASS :Not enough parameters");
		return;
	}
	if (client.isRegistered())
	{
		reply(client, ERR_ALREADYREGISTRED, ":Unauthorized command (already registered)");
		return;
	}
	client.setPassOk(msg.getParams()[0] == _server.getPassword());
}
