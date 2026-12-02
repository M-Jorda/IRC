#include "network/Server.hpp"

Server::Server(int port, const std::string& password)
	: _password(password), _clients(), _disconnected()
{
	(void)port;
}

Server::~Server()
{
}

const std::string&	Server::getPassword() const
{
	return _password;
}

std::map<int, Client>&	Server::getClients()
{
	return _clients;
}

// Le vrai Server marque le client et le retire en fin de tour de boucle (B-3).
// Ici on retient seulement que la demande a été faite.
void	Server::disconnect(Client& c)
{
	_disconnected.insert(c.getFd());
}

// Range une copie dans la map, comme le vrai Server, et renvoie la fiche rangée :
// son adresse ne changera plus (Q-2).
Client&	Server::addClient(int fd, const std::string& host)
{
	_clients[fd] = Client(fd, host);
	return _clients[fd];
}

// Après cet appel, tout Client* gardé vers cette fiche pointe dans le vide.
void	Server::removeClient(int fd)
{
	_clients.erase(fd);
}

bool	Server::wasDisconnected(int fd) const
{
	return _disconnected.find(fd) != _disconnected.end();
}
