#ifndef SERVER_HPP
#define SERVER_HPP

#include <map>
#include <set>
#include <string>

#include "network/Client.hpp"

// FAUX serveur, pour les tests de la moitié B : les mêmes méthodes « pour la moitié B »
// que le vrai Server (Q-4), mais aucun socket. Les tests y ajoutent des clients à la main.
class Server
{
public:
	Server(int port, const std::string& password);
	~Server();

	// ---- Comme le vrai Server ----
	const std::string&		getPassword() const;
	std::map<int, Client>&	getClients();
	void					disconnect(Client& c);	// note le fd ; ne détruit rien

	// ---- Tests seulement ----
	Client&					addClient(int fd, const std::string& host);
	void					removeClient(int fd);	// détruit la fiche, comme le vrai Server en fin de tour
	bool					wasDisconnected(int fd) const;

private:
	std::string				_password;
	std::map<int, Client>	_clients;
	std::set<int>			_disconnected;	// fd des clients passés par disconnect

	// Copie interdite (C++98) : déclarés, jamais définis.
	Server(const Server& other);
	Server&	operator=(const Server& other);
};

#endif
