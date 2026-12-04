#ifndef SERVER_HPP
#define SERVER_HPP

#include <map>
#include <string>
#include <vector>

#include <poll.h>

#include "irc/CommandHandler.hpp"
#include "network/Client.hpp"

// Le serveur : garde le port et le mot de passe, ouvre le socket d'écoute (start)
// et fait tourner la boucle poll (run). Possède tous les fd et les ferme lui-même :
// il ne doit donc jamais être copié.
class Server
{
public:
	Server(int port, const std::string& password);
	~Server();

	void					start();
	void					run();

	// ---- Pour la moitié B (Q-4) ----
	const std::string&		getPassword() const;
	std::map<int, Client>&	getClients();		// clé = fd ; ne pas y ajouter ni retirer de client
	// Demande la fermeture de c : ce qui est déjà dans son buffer d'envoi part d'abord,
	// tant que c le lit. c reste valide jusqu'à la fin du tour de boucle, puis
	// handleDisconnect(c) est appelé.
	void					disconnect(Client& c);

private:
	int						_port;
	std::string				_password;
	int						_listenFd;	// -1 tant qu'il n'est pas ouvert
	int						_spareFd;	// fd de réserve, rendu le temps de refuser un client (refuseClient)
	std::map<int, Client>	_clients;	// registre : une fiche ne change pas d'adresse (Q-2)
	CommandHandler			_handler;	// logique IRC (moitié B)

	int						openSocket();
	void					bindAddress(int family);

	void					buildPollSet(std::vector<pollfd>& fds) const;
	void					acceptClient();
	void					refuseClient();
	void					handleEvents(Client& c, const pollfd& p);
	void					readFrom(Client& c);
	void					writeTo(Client& c);
	void					removeClosedClients();

	// Copie interdite (C++98) : déclarés, jamais définis.
	Server(const Server& other);
	Server&	operator=(const Server& other);
};

#endif
