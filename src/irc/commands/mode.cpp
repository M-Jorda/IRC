#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <sstream>
#include <vector>

#include "irc/Replies.hpp"
#include "network/Client.hpp"

// Lit une limite de membres. Renvoie 0 si le texte n'est pas un nombre valable.
// Le texte est vérifié AVANT la conversion : avec 5 chiffres au plus, aucun débordement.
// Un nombre ne commence pas par 0 : cela écarte "0" et "007" d'un seul coup.
static std::size_t	parseLimit(const std::string& text)
{
	std::size_t	limit = 0;

	if (text.empty() || text.size() > 5 || text[0] == '0')
		return 0;
	if (text.find_first_not_of("0123456789") != std::string::npos)
		return 0;
	std::istringstream	iss(text);
	iss >> limit;
	return limit;
}

// MODE <canal>                    : lire les modes.
// MODE <canal> <modes> [<params>] : les changer, réservé aux opérateurs.
void	CommandHandler::cmdMode(Client& client, const Message& msg)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (params.empty())
	{
		reply(client, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters");
		return;
	}
	// "MODE alice +i" : mode d'un utilisateur, envoyé par irssi à la connexion. Non géré.
	if (params[0].empty() || params[0][0] != '#')
		return;
	Channel*	channel = findChannel(params[0]);

	if (channel == NULL)
		reply(client, ERR_NOSUCHCHANNEL, params[0] + " :No such channel");
	else if (params.size() == 1)
		reply(client, RPL_CHANNELMODEIS, channel->getName() + " "
			+ channel->modeString(channel->isMember(&client)));
	// "MODE #chan b" : irssi demande la liste des bans en entrant. Elle est toujours vide.
	else if (params.size() == 2 && params[1] == "b")
		reply(client, RPL_ENDOFBANLIST, channel->getName() + " :End of channel ban list");
	else if (!channel->isMember(&client))
		reply(client, ERR_NOTONCHANNEL, channel->getName() + " :You're not on that channel");
	else if (!channel->isOperator(&client))
		reply(client, ERR_CHANOPRIVSNEEDED, channel->getName() + " :You're not channel operator");
	else
		applyModes(client, *channel, msg);
}

// Lit la chaîne de modes lettre par lettre. Exemple : "+k-l+o pw bob".
//   '+' ou '-' change le signe courant ; chaque lettre est appliquée avec ce signe ;
//   k, l et o vont chercher leur paramètre à la suite ("pw" pour k, "bob" pour o).
// À la fin, tous les membres reçoivent UNE ligne MODE avec ce qui a vraiment été appliqué.
void	CommandHandler::applyModes(Client& client, Channel& channel, const Message& msg)
{
	const std::string&	modes = msg.getParams()[1];
	ModeRun				run;

	run.adding = true;
	run.nextArg = 2;
	run.lastSign = 0;
	for (std::size_t i = 0; i < modes.size(); ++i)
	{
		char	c = modes[i];

		if (c == '+' || c == '-')
			run.adding = (c == '+');
		else if (c == 'i' || c == 't')
			applyFlag(channel, c, run);
		else if (c == 'k')
			applyKey(client, channel, msg, run);
		else if (c == 'l')
			applyLimit(client, channel, msg, run);
		else if (c == 'o')
			applyOperator(client, channel, msg, run);
		else
			reply(client, ERR_UNKNOWNMODE, std::string(1, c) + " :is unknown mode char to me");
	}
	if (!run.letters.empty())
		channel.broadcast(":" + prefix(client) + " MODE " + channel.getName() + " "
			+ run.letters + run.args + "\r\n", NULL);
}

// i (sur invitation) et t (sujet réservé aux opérateurs) : deux interrupteurs, sans paramètre.
void	CommandHandler::applyFlag(Channel& channel, char letter, ModeRun& run)
{
	if (letter == 'i')
		channel.setInviteOnly(run.adding);
	else
		channel.setTopicRestricted(run.adding);
	recordMode(run, letter, "");
}

// k : la clé (mot de passe) du canal. +k exige un paramètre.
void	CommandHandler::applyKey(Client& client, Channel& channel, const Message& msg, ModeRun& run)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (!run.adding)
	{
		// Les clients IRC envoient l'ancienne clé avec -k : on la saute si elle est là.
		if (run.nextArg < params.size())
			++run.nextArg;
		channel.setKey("");
		recordMode(run, 'k', "*");
		return;
	}
	if (run.nextArg >= params.size())
	{
		reply(client, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters");
		return;
	}
	const std::string&	key = params[run.nextArg];

	++run.nextArg;	// le paramètre est consommé, même si la clé est refusée
	// Une clé vide, avec un espace ou une virgule, ou qui commence par ':' ne pourrait
	// pas être redonnée dans un JOIN ni affichée dans la liste des modes.
	if (key.empty() || key[0] == ':' || key.find_first_of(" ,") != std::string::npos)
		return;
	channel.setKey(key);
	recordMode(run, 'k', key);
}

// l : le nombre maximum de membres. +l exige un nombre, -l ne prend aucun paramètre.
void	CommandHandler::applyLimit(Client& client, Channel& channel, const Message& msg, ModeRun& run)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (!run.adding)
	{
		channel.setLimit(0);
		recordMode(run, 'l', "");
		return;
	}
	if (run.nextArg >= params.size())
	{
		reply(client, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters");
		return;
	}
	const std::string&	text = params[run.nextArg];
	std::size_t			limit = parseLimit(text);

	++run.nextArg;	// le paramètre est consommé, même si le nombre est refusé
	if (limit == 0)
		return;
	channel.setLimit(limit);
	recordMode(run, 'l', text);
}

// o : donner ou retirer le rôle d'opérateur à un membre du canal.
void	CommandHandler::applyOperator(Client& client, Channel& channel, const Message& msg, ModeRun& run)
{
	const std::vector<std::string>&	params = msg.getParams();

	if (run.nextArg >= params.size())
	{
		reply(client, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters");
		return;
	}
	const std::string&	nick = params[run.nextArg];
	Client*				target = findRegistered(nick);

	++run.nextArg;	// le paramètre est consommé, même si le pseudo est inconnu
	if (target == NULL)
	{
		reply(client, ERR_NOSUCHNICK, nick + " :No such nick/channel");
		return;
	}
	if (!channel.isMember(target))
	{
		reply(client, ERR_USERNOTINCHANNEL, target->getNick() + " " + channel.getName()
			+ " :They aren't on that channel");
		return;
	}
	if (run.adding)
		channel.addOperator(target);
	else
		channel.removeOperator(target);
	recordMode(run, 'o', target->getNick());	// le pseudo réel, pas celui tapé
}

// Note un changement appliqué, pour la ligne MODE envoyée à la fin.
// Le signe n'est écrit que s'il change : "+i" puis "+t" donne "+it", pas "+i+t".
void	CommandHandler::recordMode(ModeRun& run, char letter, const std::string& arg)
{
	char	sign = '-';

	if (run.adding)
		sign = '+';
	if (sign != run.lastSign)
	{
		run.letters += sign;
		run.lastSign = sign;
	}
	run.letters += letter;
	if (!arg.empty())
		run.args += " " + arg;
}
