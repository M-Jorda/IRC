#include "network/Server.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

// Erreur fatale au démarrage : "<appel>: <raison système>" (I2-2). Ne ferme rien :
// c'est le destructeur qui ferme le fd déjà ouvert (I2-1).
static std::runtime_error sysError(const char* call)
{
	return std::runtime_error(std::string(call) + ": " + std::strerror(errno));
}

Server::Server(int port, const std::string& password)
	: _port(port), _password(password), _listenFd(-1)
{
}

Server::~Server()
{
	if (_listenFd != -1)
		close(_listenFd);
}

void Server::start()
{
	int	family = openSocket();

	bindAddress(family);
	if (listen(_listenFd, SOMAXCONN) == -1)
		throw sysError("listen");
	// accept ne bloquera jamais, même si le client est reparti entre poll et accept.
	// Seule forme de fcntl autorisée par le sujet (IV.2).
	if (fcntl(_listenFd, F_SETFL, O_NONBLOCK) == -1)
		throw sysError("fcntl");
}

// Ouvre le socket d'écoute : IPv6 double pile (accepte aussi IPv4), sinon IPv4 seul (D3).
// Renvoie la famille ouverte, AF_INET6 ou AF_INET.
int Server::openSocket()
{
	int	family = AF_INET6;

	_listenFd = socket(AF_INET6, SOCK_STREAM, 0);
	if (_listenFd != -1)
	{
		int	off = 0;
		if (setsockopt(_listenFd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off)) == -1)
			throw sysError("setsockopt(IPV6_V6ONLY)");
	}
	else
	{
		family = AF_INET;
		_listenFd = socket(AF_INET, SOCK_STREAM, 0);
		if (_listenFd == -1)
			throw sysError("socket");
	}

	// Relancer le serveur juste après l'avoir arrêté sans "Address already in use".
	int	on = 1;
	if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1)
		throw sysError("setsockopt(SO_REUSEADDR)");
	return family;
}

// Attache le socket au port, sur toutes les interfaces (D4).
// htons : le port doit être en ordre des octets réseau (gros-boutiste).
void Server::bindAddress(int family)
{
	int	ret;

	if (family == AF_INET6)
	{
		sockaddr_in6	addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin6_family = AF_INET6;
		addr.sin6_port = htons(static_cast<uint16_t>(_port));
		addr.sin6_addr = in6addr_any;
		ret = bind(_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
	}
	else
	{
		sockaddr_in	addr;
		std::memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_port = htons(static_cast<uint16_t>(_port));
		addr.sin_addr.s_addr = htonl(INADDR_ANY);
		ret = bind(_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
	}
	if (ret == -1)
		throw sysError("bind");
}

const std::string&	Server::getPassword() const
{
	return _password;
}
