#include "irc/CommandHandler.hpp"

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"
#include "network/Server.hpp"

// USER <user> <mode> <inutilisé> :<nom réel> : dernière pièce de l'enregistrement.
// Seuls le premier et le quatrième paramètre nous servent.
void	CommandHandler::cmdUser(Client& client, const Message& msg)
{
	if (msg.getParams().size() < 4)
	{
		reply(client, ERR_NEEDMOREPARAMS, "USER :Not enough parameters");
		return;
	}
	if (client.isRegistered())
	{
		reply(client, ERR_ALREADYREGISTRED, ":Unauthorized command (already registered)");
		return;
	}
	if (!isValidUser(msg.getParams()[0]))
	{
		reply(client, ERR_NEEDMOREPARAMS, "USER :Your username is not valid");
		return;
	}
	client.setUser(msg.getParams()[0]);
	client.setRealname(msg.getParams()[3]);
	tryRegister(client);
}

// Appelé après chaque NICK et chaque USER. Dès que le client a les deux, on tranche :
// mauvais mot de passe, il est déconnecté ; pseudo pris entre-temps, il doit en choisir
// un autre ; sinon il est enregistré.
void	CommandHandler::tryRegister(Client& client)
{
	if (client.isRegistered() || client.getNick().empty() || client.getUser().empty())
		return;
	if (!client.isPassOk())
	{
		reply(client, ERR_PASSWDMISMATCH, ":Password incorrect");
		client.queue("ERROR :Closing Link: " + client.getHost() + " (Bad password)\r\n");
		_server.disconnect(client);
		return;
	}
	// Un pseudo n'est réservé qu'ici, une fois le mot de passe vérifié : sinon un client
	// qui ne le connaît pas pourrait bloquer le pseudo de quelqu'un d'autre.
	if (findRegistered(client.getNick()) != NULL)
	{
		const std::string	taken = client.getNick();

		client.setNick("");
		reply(client, ERR_NICKNAMEINUSE, taken + " :Nickname is already in use");
		return;
	}
	client.setRegistered(true);
	sendWelcome(client);
}

// Ce qu'un client IRC attend à la connexion : 001 à 004, puis le message du jour.
// irssi considère la connexion établie quand il reçoit le 001.
void	CommandHandler::sendWelcome(Client& client)
{
	const std::string	name = SERVER_NAME;

	reply(client, RPL_WELCOME, ":Welcome to the Internet Relay Network " + prefix(client));
	reply(client, RPL_YOURHOST, ":Your host is " + name + ", running version 1.0");
	reply(client, RPL_CREATED, ":This server was created for the 42 ft_irc project");
	reply(client, RPL_MYINFO, name + " 1.0 o itkol");
	reply(client, RPL_MOTDSTART, ":- " + name + " Message of the day -");
	reply(client, RPL_MOTD, ":- Welcome to " + name);
	reply(client, RPL_ENDOFMOTD, ":End of MOTD command");
}
