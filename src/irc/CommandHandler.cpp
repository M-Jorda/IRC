#include "irc/CommandHandler.hpp"

#include <cstddef>
#include <exception>
#include <vector>

#include "irc/Replies.hpp"
#include "irc/utils.hpp"
#include "network/Client.hpp"
#include "network/Server.hpp"

// Une ligne IRC fait 512 octets au plus, "\r\n" compris (RFC 2812, 2.3) : 510 caractères utiles.
static const std::size_t	MAX_LINE_LENGTH = 510;

CommandHandler::CommandHandler(Server& server)
	: _server(server), _channels()
{
}

CommandHandler::~CommandHandler()
{
}

// Le point d'entrée : une ligne reçue devient un Message, puis on choisit quoi en faire.
// Ce qui dépasse la longueur permise est coupé. Sans cette limite, une seule ligne très
// longue (la même cible répétée des centaines de fois dans un PRIVMSG) remplissait le
// buffer d'envoi d'un autre client, que le serveur finissait par déconnecter.
void	CommandHandler::handleLine(Client& client, const std::string& line)
{
	Message				msg(line.substr(0, MAX_LINE_LENGTH));
	const std::string&	command = msg.getCommand();

	// Rien à répondre : ligne sans commande, négociation d'irssi (CAP), réponse à un PING (PONG).
	if (command.empty() || command == "CAP" || command == "PONG")
		return;
	// Toujours permises : s'enregistrer, ou partir.
	if (command == "PASS")
		cmdPass(client, msg);
	else if (command == "NICK")
		cmdNick(client, msg);
	else if (command == "USER")
		cmdUser(client, msg);
	else if (command == "QUIT")
		cmdQuit(client, msg);
	// Tout le reste demande d'être enregistré (PASS + NICK + USER acceptés).
	else if (!client.isRegistered())
		reply(client, ERR_NOTREGISTERED, ":You have not registered");
	else
		dispatchRegistered(client, msg);
}

// Les commandes réservées aux clients enregistrés : une simple suite de if.
void	CommandHandler::dispatchRegistered(Client& client, const Message& msg)
{
	const std::string&	command = msg.getCommand();

	if (command == "PING")
		cmdPing(client, msg);
	else if (command == "JOIN")
		cmdJoin(client, msg);
	else if (command == "PART")
		cmdPart(client, msg);
	else if (command == "PRIVMSG")
		cmdPrivmsg(client, msg);
	else if (command == "TOPIC")
		cmdTopic(client, msg);
	else if (command == "INVITE")
		cmdInvite(client, msg);
	else if (command == "KICK")
		cmdKick(client, msg);
	else if (command == "MODE")
		cmdMode(client, msg);
	else if (command == "WHO")
		cmdWho(client, msg);
	else
		reply(client, ERR_UNKNOWNCOMMAND, command + " :Unknown command");
}

// A appelle cette méthode une fois pour chaque client qui part, quelle que soit la raison,
// puis détruit sa fiche. Après un QUIT, le client n'a déjà plus aucun canal : rien n'est envoyé.
// Si prévenir les voisins échoue (plus de mémoire), le client sort quand même de ses canaux :
// sinon un canal garderait un pointeur vers une fiche détruite.
void	CommandHandler::handleDisconnect(Client& client)
{
	try
	{
		leaveAllChannels(client, "Connection closed");
	}
	catch (const std::exception&)
	{
		removeFromChannels(client);
		throw;	// A écrit l'erreur dans son journal
	}
}

// Les autres clients qui partagent au moins un canal avec celui-ci.
// Un std::set garantit que chacun n'y est qu'une fois, même avec plusieurs canaux en commun.
std::set<Client*>	CommandHandler::peersOf(Client& client)
{
	std::set<Client*>	peers;

	for (std::map<std::string, Channel>::iterator it = _channels.begin(); it != _channels.end(); ++it)
	{
		const std::vector<Client*>&	members = it->second.getMembers();

		if (it->second.isMember(&client))
			peers.insert(members.begin(), members.end());
	}
	peers.erase(&client);
	return peers;
}

// Le client quitte le serveur : ceux qui le voyaient reçoivent un QUIT, puis il est
// effacé de tous les canaux.
void	CommandHandler::leaveAllChannels(Client& client, const std::string& reason)
{
	const std::string	line = ":" + prefix(client) + " QUIT :" + reason + "\r\n";
	std::set<Client*>	peers = peersOf(client);

	for (std::set<Client*>::iterator peer = peers.begin(); peer != peers.end(); ++peer)
		(*peer)->queue(line);
	removeFromChannels(client);
}

// Efface le client de TOUS les canaux (il peut être seulement invité dans certains) et
// supprime ceux qui se retrouvent vides. Rien n'est alloué ici : cette méthode ne peut
// pas échouer, même sans mémoire.
void	CommandHandler::removeFromChannels(Client& client)
{
	// Supprimer pendant le parcours d'une map : erase(it++) avance AVANT que l'élément
	// disparaisse. Un erase(it) suivi de ++it utiliserait un itérateur détruit.
	std::map<std::string, Channel>::iterator	it = _channels.begin();
	while (it != _channels.end())
	{
		it->second.remove(&client);
		if (it->second.isEmpty())
			_channels.erase(it++);
		else
			++it;
	}
}

// Un canal sans membre n'existe plus : le prochain qui y entre le recrée et en devient opérateur.
void	CommandHandler::eraseIfEmpty(const std::string& name)
{
	Channel*	channel = findChannel(name);

	if (channel != NULL && channel->isEmpty())
		_channels.erase(toLower(name));
}

// Une réponse numérique : ":ircserv <code> <pseudo> <texte>". Sans pseudo, on met "*".
void	CommandHandler::reply(Client& client, const std::string& code, const std::string& text) const
{
	std::string	nick = client.getNick();

	if (nick.empty())
		nick = "*";
	client.queue(std::string(":") + SERVER_NAME + " " + code + " " + nick + " " + text + "\r\n");
}

// Le préfixe d'un message relayé : il dit aux autres clients de qui vient le message.
std::string	CommandHandler::prefix(const Client& client) const
{
	return client.getNick() + "!" + client.getUser() + "@" + client.getHost();
}

// Cherche un client enregistré par son pseudo, sans tenir compte de la casse. NULL s'il
// n'existe pas. Un client qui n'a pas fini de s'enregistrer n'a pas encore prouvé qu'il
// connaît le mot de passe : pour les autres il n'existe pas, et le pseudo qu'il s'est
// choisi ne lui est pas réservé.
Client*	CommandHandler::findRegistered(const std::string& nick)
{
	std::map<int, Client>&	clients = _server.getClients();
	const std::string		wanted = toLower(nick);

	for (std::map<int, Client>::iterator it = clients.begin(); it != clients.end(); ++it)
	{
		Client&	current = it->second;

		if (current.isRegistered() && toLower(current.getNick()) == wanted)
			return &current;
	}
	return NULL;
}

// Cherche un canal par son nom, sans tenir compte de la casse. NULL s'il n'existe pas.
Channel*	CommandHandler::findChannel(const std::string& name)
{
	std::map<std::string, Channel>::iterator	it = _channels.find(toLower(name));

	if (it == _channels.end())
		return NULL;
	return &it->second;
}
