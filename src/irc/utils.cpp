#include "irc/utils.hpp"

// La RFC 2812 limite un pseudo à 9 caractères ; 30 évite de refuser irssi quand
// son pseudo par défaut est plus long.
static const std::size_t	MAX_NICK_LENGTH = 30;
static const std::size_t	MAX_CHANNEL_LENGTH = 50;

static bool	isLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool	isDigit(char c)
{
	return c >= '0' && c <= '9';
}

// Les caractères spéciaux admis dans un pseudo (RFC 2812, 2.3.1).
static bool	isNickSpecial(char c)
{
	return std::string("[]\\`_^{|}").find(c) != std::string::npos;
}

std::string	toLower(const std::string& text)
{
	std::string	result(text);

	for (std::size_t i = 0; i < result.size(); ++i)
	{
		if (result[i] >= 'A' && result[i] <= 'Z')
			result[i] += 'a' - 'A';
	}
	return result;
}

std::vector<std::string>	splitList(const std::string& list)
{
	std::vector<std::string>	items;
	std::string					item;

	for (std::size_t i = 0; i < list.size(); ++i)
	{
		if (list[i] != ',')
			item += list[i];
		else if (!item.empty())
		{
			items.push_back(item);
			item.clear();
		}
	}
	if (!item.empty())
		items.push_back(item);
	return items;
}

bool	isValidNick(const std::string& nick)
{
	if (nick.empty() || nick.size() > MAX_NICK_LENGTH)
		return false;
	// Ni chiffre ni '-' en premier : un pseudo ne doit pas ressembler à un nombre.
	if (!isLetter(nick[0]) && !isNickSpecial(nick[0]))
		return false;
	for (std::size_t i = 1; i < nick.size(); ++i)
	{
		char	c = nick[i];

		if (!isLetter(c) && !isNickSpecial(c) && !isDigit(c) && c != '-')
			return false;
	}
	return true;
}

bool	isValidChannelName(const std::string& name)
{
	if (name.size() < 2 || name.size() > MAX_CHANNEL_LENGTH)
		return false;
	if (name[0] != '#')
		return false;
	// L'espace sépare les paramètres, la virgule sépare les canaux d'une liste,
	// le caractère 7 (\a) est interdit par la RFC.
	return name.find_first_of(" ,\a") == std::string::npos;
}
