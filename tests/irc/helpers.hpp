#ifndef HELPERS_HPP
#define HELPERS_HPP

#include <string>

#include "network/Client.hpp"

// Renvoie ce qui a été mis en file pour ce client, puis vide la file.
std::string	sent(Client& client);

#endif
