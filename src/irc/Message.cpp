#include "irc/Message.hpp"

// Avance pos jusqu'au premier caractère qui n'est pas un espace.
static void	skipSpaces(const std::string& text, std::size_t& pos)
{
	while (pos < text.size() && text[pos] == ' ')
		++pos;
}

// Renvoie le mot qui commence à pos et place pos juste après lui.
static std::string	nextWord(const std::string& text, std::size_t& pos)
{
	std::size_t	start = pos;

	while (pos < text.size() && text[pos] != ' ')
		++pos;
	return text.substr(start, pos - start);
}

// ASCII seulement, comme toLower (irc/utils.hpp).
static std::string	toUpper(const std::string& text)
{
	std::string	result(text);

	for (std::size_t i = 0; i < result.size(); ++i)
	{
		if (result[i] >= 'a' && result[i] <= 'z')
			result[i] -= 'a' - 'A';
	}
	return result;
}

Message::Message()
	: _command(), _params()
{
}

Message::Message(const std::string& line)
	: _command(), _params()
{
	// 1. Rien après un \r ou un \n : une ligne ne doit pas pouvoir en cacher une deuxième.
	std::string	text = line.substr(0, line.find_first_of("\r\n"));
	std::size_t	pos = 0;

	// 2. Un premier mot en ':' est un préfixe (":nick!user@host") : on le saute.
	skipSpaces(text, pos);
	if (pos < text.size() && text[pos] == ':')
	{
		nextWord(text, pos);
		skipSpaces(text, pos);
	}
	// 3. La commande, en majuscules : "join" et "JOIN" sont la même commande.
	_command = toUpper(nextWord(text, pos));
	skipSpaces(text, pos);
	// 4. Les paramètres. Un mot en ':' prend tout le reste de la ligne, espaces compris.
	while (pos < text.size())
	{
		if (text[pos] == ':')
		{
			_params.push_back(text.substr(pos + 1));
			return;
		}
		_params.push_back(nextWord(text, pos));
		skipSpaces(text, pos);
	}
}

Message::Message(const Message& other)
	: _command(other._command), _params(other._params)
{
}

Message&	Message::operator=(const Message& other)
{
	if (this != &other)
	{
		_command = other._command;
		_params = other._params;
	}
	return *this;
}

Message::~Message()
{
}

const std::string&	Message::getCommand() const
{
	return _command;
}

const std::vector<std::string>&	Message::getParams() const
{
	return _params;
}
