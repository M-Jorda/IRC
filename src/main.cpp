#include <cctype>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>

#include "network/Server.hpp"

// Port strict : uniquement des chiffres (ni espace, ni signe), 5 au plus, puis 1–65535.
// Le texte est vérifié AVANT la conversion : avec 5 chiffres au plus, aucun débordement possible.
static bool parsePort(const char* arg, int& port)
{
	std::string	text(arg);

	if (text.empty() || text.size() > 5)
		return false;
	for (std::string::size_type i = 0; i < text.size(); ++i)
		if (!std::isdigit(static_cast<unsigned char>(text[i])))
			return false;

	std::istringstream	iss(text);
	iss >> port;
	return port >= 1 && port <= 65535;
}

// Mot de passe (D1) : non vide, sans espace ni caractère de contrôle, pas de longueur max.
// Pas de ':' en tête non plus : dans "PASS :secret", le ':' annonce le dernier paramètre
// et n'en fait pas partie, aucun client ne pourrait donc donner ce mot de passe.
static bool isValidPassword(const std::string& password)
{
	if (password.empty() || password[0] == ':')
		return false;
	for (std::string::size_type i = 0; i < password.size(); ++i)
	{
		unsigned char	c = static_cast<unsigned char>(password[i]);
		if (std::isspace(c) || std::iscntrl(c))
			return false;
	}
	return true;
}

int main(int argc, char** argv)
{
	if (argc != 3)
	{
		std::cerr << "Usage: " << (argc > 0 && argv[0][0] != '\0' ? argv[0] : "ircserv") << " <port> <password>" << std::endl;
		return 1;
	}

	int	port;
	if (!parsePort(argv[1], port))
	{
		std::cerr << "Error: invalid port '" << argv[1]
				  << "': expected an integer between 1 and 65535" << std::endl;
		return 1;
	}

	std::string	password(argv[2]);
	if (!isValidPassword(password))
	{
		std::cerr << "Error: invalid password: must not be empty, start with ':'"
				  << " or contain spaces or control characters" << std::endl;
		return 1;
	}

	// Seul point de capture des erreurs fatales de Server (D8).
	try
	{
		Server	server(port, password);
		server.start();
		server.run();
	}
	catch (const std::exception& e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return 1;
	}

	return 0;
}
