#include "helpers.hpp"

// Seul endroit qui lit le buffer d'envoi : getOutput et consumeOutput sont réservés à Server,
// le code de src/irc/ ne les appelle jamais.
std::string	sent(Client& client)
{
	std::string	out = client.getOutput();

	client.consumeOutput(out.size());
	return out;
}
