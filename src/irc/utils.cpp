#include "irc/utils.hpp"

// La RFC 2812 limite un pseudo à 9 caractères ; 30 évite de refuser irssi quand
// son pseudo par défaut est plus long.
static const std::size_t	MAX_NICK_LENGTH = 30;
static const std::size_t	MAX_CHANNEL_LENGTH = 50;
static const std::size_t	MAX_USER_LENGTH = 30;

static bool	isLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static bool	isDigit(char c)
{
	return c >= '0' && c <= '9';
}

// Espace, caractère de contrôle (\r, \n, \a, octet nul, échappement...) ou DEL :
// jamais dans un nom. Les octets au-delà de 127 (lettres accentuées en UTF-8) restent permis.
static bool	isBlankOrControl(char c)
{
	unsigned char	byte = static_cast<unsigned char>(c);

	return byte <= ' ' || byte == 127;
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
	const std::vector<std::string>	all = splitListKeepEmpty(list);
	std::vector<std::string>		items;

	for (std::size_t i = 0; i < all.size(); ++i)
	{
		if (!all[i].empty())
			items.push_back(all[i]);
	}
	return items;
}

// On part d'un élément vide ; chaque virgule en ouvre un nouveau.
std::vector<std::string>	splitListKeepEmpty(const std::string& list)
{
	std::vector<std::string>	items(1);

	for (std::size_t i = 0; i < list.size(); ++i)
	{
		if (list[i] == ',')
			items.push_back(std::string());
		else
			items.back() += list[i];
	}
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
	// La virgule sépare les canaux d'une liste. Un espace ou un caractère de contrôle
	// (dont le caractère 7, interdit par la RFC) serait relayé tel quel aux autres clients.
	for (std::size_t i = 1; i < name.size(); ++i)
	{
		if (name[i] == ',' || isBlankOrControl(name[i]))
			return false;
	}
	return true;
}

bool	isValidUser(const std::string& user)
{
	if (user.empty() || user.size() > MAX_USER_LENGTH)
		return false;
	// '!' et '@' séparent les parties du préfixe "nick!user@host" : un user qui en
	// contient ferait croire aux autres clients à un autre hôte.
	for (std::size_t i = 0; i < user.size(); ++i)
	{
		if (user[i] == '!' || user[i] == '@' || isBlankOrControl(user[i]))
			return false;
	}
	return true;
}
