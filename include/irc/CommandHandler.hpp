#ifndef COMMANDHANDLER_HPP
#define COMMANDHANDLER_HPP

#include <cstddef>
#include <map>
#include <set>
#include <string>

#include "irc/Channel.hpp"
#include "irc/Message.hpp"

// Pas d'include de Server.hpp ni de Client.hpp ici : Server.hpp inclut déjà ce fichier,
// ce serait une inclusion circulaire. Ce sont les .cpp qui les incluent.
class Server;
class Client;

// Toute la logique IRC : reçoit une ligne, exécute la commande, met les réponses en file.
// Possède les canaux. Ne touche jamais à un socket.
class CommandHandler
{
public:
	explicit CommandHandler(Server& server);
	~CommandHandler();

	void	handleLine(Client& client, const std::string& line);	// A → B : une ligne, sans "\r\n"
	void	handleDisconnect(Client& client);						// A → B : ce client va être détruit

private:
	// Une commande MODE en cours : signe courant, prochain paramètre à lire, ce qui a été appliqué.
	struct ModeRun
	{
		bool					adding;
		std::size_t				nextArg;
		char					lastSign;
		std::string				letters;
		std::string				args;
	};

	Server&							_server;
	std::map<std::string, Channel>	_channels;	// clé = nom du canal en minuscules

	// Copie interdite (C++98) : déclarés, jamais définis.
	CommandHandler();
	CommandHandler(const CommandHandler& other);
	CommandHandler&	operator=(const CommandHandler& other);

	void	dispatchRegistered(Client& client, const Message& msg);

	// Une méthode par commande : src/irc/commands/<nom>.cpp
	void	cmdPass(Client& client, const Message& msg);
	void	cmdNick(Client& client, const Message& msg);
	void	cmdUser(Client& client, const Message& msg);
	void	cmdPing(Client& client, const Message& msg);
	void	cmdQuit(Client& client, const Message& msg);
	void	cmdJoin(Client& client, const Message& msg);
	void	cmdPart(Client& client, const Message& msg);
	void	cmdPrivmsg(Client& client, const Message& msg);
	void	cmdTopic(Client& client, const Message& msg);
	void	cmdInvite(Client& client, const Message& msg);
	void	cmdKick(Client& client, const Message& msg);
	void	cmdMode(Client& client, const Message& msg);
	void	cmdWho(Client& client, const Message& msg);

	// Enregistrement (user.cpp)
	void	tryRegister(Client& client);
	void	sendWelcome(Client& client);

	// Canaux
	void				joinChannel(Client& client, const std::string& name, const std::string& key);
	bool				canJoin(Client& client, const Channel& channel, const std::string& key);
	void				sendNames(Client& client, const Channel& channel);
	void				sendPrivmsg(Client& from, const std::string& target, const std::string& text);
	void				leaveAllChannels(Client& client, const std::string& reason);
	void				eraseIfEmpty(const std::string& name);
	std::set<Client*>	peersOf(Client& client);

	// MODE (mode.cpp)
	void	applyModes(Client& client, Channel& channel, const Message& msg);
	void	applyFlag(Channel& channel, char letter, ModeRun& run);
	void	applyKey(Client& client, Channel& channel, const Message& msg, ModeRun& run);
	void	applyLimit(Client& client, Channel& channel, const Message& msg, ModeRun& run);
	void	applyOperator(Client& client, Channel& channel, const Message& msg, ModeRun& run);
	void	recordMode(ModeRun& run, char letter, const std::string& arg);

	// Outils
	void		reply(Client& client, const std::string& code, const std::string& text) const;
	std::string	prefix(const Client& client) const;		// "nick!user@host"
	Client*		findClient(const std::string& nick);	// sans tenir compte de la casse ; NULL si absent
	Client*		findRegistered(const std::string& nick);	// idem, mais NULL aussi s'il n'est pas enregistré
	Channel*	findChannel(const std::string& name);	// idem
};

#endif
