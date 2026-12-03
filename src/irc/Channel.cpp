#include "irc/Channel.hpp"

#include <algorithm>
#include <sstream>

#include "network/Client.hpp"

Channel::Channel()
	: _name(), _topic(), _key(), _limit(0), _inviteOnly(false), _topicRestricted(false),
	  _members(), _operators(), _invited()
{
}

Channel::Channel(const std::string& name)
	: _name(name), _topic(), _key(), _limit(0), _inviteOnly(false), _topicRestricted(false),
	  _members(), _operators(), _invited()
{
}

// La copie recopie les pointeurs, pas les clients : le canal ne possède aucun Client.
Channel::Channel(const Channel& other)
	: _name(other._name), _topic(other._topic), _key(other._key), _limit(other._limit),
	  _inviteOnly(other._inviteOnly), _topicRestricted(other._topicRestricted),
	  _members(other._members), _operators(other._operators), _invited(other._invited)
{
}

Channel&	Channel::operator=(const Channel& other)
{
	if (this != &other)
	{
		_name = other._name;
		_topic = other._topic;
		_key = other._key;
		_limit = other._limit;
		_inviteOnly = other._inviteOnly;
		_topicRestricted = other._topicRestricted;
		_members = other._members;
		_operators = other._operators;
		_invited = other._invited;
	}
	return *this;
}

// Rien à libérer : les Client appartiennent à Server.
Channel::~Channel()
{
}

const std::string&	Channel::getName() const
{
	return _name;
}

const std::string&	Channel::getTopic() const
{
	return _topic;
}

void	Channel::setTopic(const std::string& topic)
{
	_topic = topic;
}

const std::string&	Channel::getKey() const
{
	return _key;
}

void	Channel::setKey(const std::string& key)
{
	_key = key;
}

std::size_t	Channel::getLimit() const
{
	return _limit;
}

void	Channel::setLimit(std::size_t limit)
{
	_limit = limit;
}

bool	Channel::isInviteOnly() const
{
	return _inviteOnly;
}

void	Channel::setInviteOnly(bool on)
{
	_inviteOnly = on;
}

bool	Channel::isTopicRestricted() const
{
	return _topicRestricted;
}

void	Channel::setTopicRestricted(bool on)
{
	_topicRestricted = on;
}

bool	Channel::isMember(const Client* client) const
{
	return std::find(_members.begin(), _members.end(), client) != _members.end();
}

bool	Channel::isOperator(const Client* client) const
{
	return _operators.count(client) == 1;
}

bool	Channel::isInvited(const Client* client) const
{
	return _invited.count(client) == 1;
}

bool	Channel::isEmpty() const
{
	return _members.empty();
}

std::size_t	Channel::memberCount() const
{
	return _members.size();
}

const std::vector<Client*>&	Channel::getMembers() const
{
	return _members;
}

void	Channel::addMember(Client* client)
{
	if (!isMember(client))
		_members.push_back(client);
	// L'invitation a servi : pour revenir après être parti, il en faudra une nouvelle.
	_invited.erase(client);
}

void	Channel::addOperator(Client* client)
{
	_operators.insert(client);
}

void	Channel::removeOperator(Client* client)
{
	_operators.erase(client);
}

void	Channel::addInvited(Client* client)
{
	_invited.insert(client);
}

// Efface le client partout, invités compris : sinon le canal garderait un pointeur
// vers un client qui va être détruit.
void	Channel::remove(Client* client)
{
	std::vector<Client*>::iterator	it = std::find(_members.begin(), _members.end(), client);

	if (it != _members.end())
		_members.erase(it);
	_operators.erase(client);
	_invited.erase(client);
}

void	Channel::broadcast(const std::string& msg, const Client* except) const
{
	for (std::size_t i = 0; i < _members.size(); ++i)
	{
		if (_members[i] != except)
			_members[i]->queue(msg);
	}
}

// Les pseudos de count membres au plus, à partir du rang first, séparés par un espace,
// '@' devant les opérateurs : "@alice bob".
std::string	Channel::namesList(std::size_t first, std::size_t count) const
{
	std::string	list;

	for (std::size_t i = first; i < _members.size() && i < first + count; ++i)
	{
		if (i > first)
			list += ' ';
		if (isOperator(_members[i]))
			list += '@';
		list += _members[i]->getNick();
	}
	return list;
}

// Les lettres dans l'ordre i, t, k, l, puis les paramètres dans le même ordre (clé, limite).
// La clé n'est montrée qu'aux membres : les autres voient "*".
std::string	Channel::modeString(bool showKey) const
{
	std::string			letters = "+";
	std::ostringstream	params;

	if (_inviteOnly)
		letters += 'i';
	if (_topicRestricted)
		letters += 't';
	if (!_key.empty())
	{
		letters += 'k';
		if (showKey)
			params << ' ' << _key;
		else
			params << " *";
	}
	if (_limit > 0)
	{
		letters += 'l';
		params << ' ' << _limit;
	}
	return letters + params.str();
}
