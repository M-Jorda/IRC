#include "network/Client.hpp"

// Au-delà, le client est coupé : il n'écoute plus (envoi) ou envoie n'importe quoi (réception).
// Une ligne IRC fait 512 octets au plus (RFC 2812, 2.3).
static const std::size_t	MAX_OUTPUT = 1024 * 1024;
static const std::size_t	MAX_PENDING_INPUT = 4096;
static const std::size_t	MAX_LINE = 512;

Client::Client()
	: _fd(-1), _host(), _inBuf(), _outBuf(), _closing(false), _dead(false),
	  _nick(), _user(), _realname(), _passOk(false), _registered(false)
{
}

Client::Client(int fd, const std::string& host)
	: _fd(fd), _host(host), _inBuf(), _outBuf(), _closing(false), _dead(false),
	  _nick(), _user(), _realname(), _passOk(false), _registered(false)
{
}

Client::Client(const Client& other)
	: _fd(other._fd), _host(other._host), _inBuf(other._inBuf), _outBuf(other._outBuf),
	  _closing(other._closing), _dead(other._dead),
	  _nick(other._nick), _user(other._user), _realname(other._realname),
	  _passOk(other._passOk), _registered(other._registered)
{
}

Client&	Client::operator=(const Client& other)
{
	if (this != &other)
	{
		_fd = other._fd;
		_host = other._host;
		_inBuf = other._inBuf;
		_outBuf = other._outBuf;
		_closing = other._closing;
		_dead = other._dead;
		_nick = other._nick;
		_user = other._user;
		_realname = other._realname;
		_passOk = other._passOk;
		_registered = other._registered;
	}
	return *this;
}

// Ne ferme pas _fd : voir Client.hpp.
Client::~Client()
{
}

int	Client::getFd() const
{
	return _fd;
}

const std::string&	Client::getHost() const
{
	return _host;
}

// Rien n'est envoyé ici : le message attend que poll signale POLLOUT (sujet IV.1).
// Un client qui ne lit plus et laisse grossir son buffer est coupé.
// Une ligne trop longue est raccourcie : les 510 premiers octets, puis "\r\n". Cela arrive
// quand un texte reçu est relayé avec, en plus, le préfixe "nick!user@host" devant.
void	Client::queue(const std::string& msg)
{
	if (_dead)
		return;
	if (msg.size() > MAX_LINE)
	{
		queue(msg.substr(0, MAX_LINE - 2) + "\r\n");
		return;
	}
	if (_outBuf.size() + msg.size() > MAX_OUTPUT)
	{
		kill();
		return;
	}
	_outBuf += msg;
}

void	Client::appendInput(const char* data, std::size_t len)
{
	_inBuf.append(data, len);
}

// Découpe sur '\n' et retire le '\r' final s'il existe : irssi envoie "\r\n", nc seulement "\n".
// Un morceau sans '\n' reste dans _inBuf jusqu'au prochain recv (paquets partiels, IV.3).
bool	Client::extractLine(std::string& line)
{
	std::string::size_type	pos = _inBuf.find('\n');

	if (pos == std::string::npos)
		return false;
	line = _inBuf.substr(0, pos);
	_inBuf.erase(0, pos + 1);
	if (!line.empty() && line[line.size() - 1] == '\r')
		line.erase(line.size() - 1);
	return true;
}

// Morceau de ligne en attente trop gros = ligne sans fin : Server coupe le client.
bool	Client::inputOverflow() const
{
	return _inBuf.size() > MAX_PENDING_INPUT;
}

bool	Client::hasOutput() const
{
	return !_outBuf.empty();
}

const std::string&	Client::getOutput() const
{
	return _outBuf;
}

// send peut n'envoyer qu'une partie : on ne retire que ce qui est vraiment parti.
void	Client::consumeOutput(std::size_t len)
{
	_outBuf.erase(0, len);
}

void	Client::markClosing()
{
	_closing = true;
}

void	Client::kill()
{
	_closing = true;
	_dead = true;
	_outBuf.clear();
}

bool	Client::isClosing() const
{
	return _closing;
}

bool	Client::isDead() const
{
	return _dead;
}

// ---- Champs de la moitié B ----

const std::string&	Client::getNick() const
{
	return _nick;
}

void	Client::setNick(const std::string& nick)
{
	_nick = nick;
}

const std::string&	Client::getUser() const
{
	return _user;
}

void	Client::setUser(const std::string& user)
{
	_user = user;
}

const std::string&	Client::getRealname() const
{
	return _realname;
}

void	Client::setRealname(const std::string& realname)
{
	_realname = realname;
}

bool	Client::isPassOk() const
{
	return _passOk;
}

void	Client::setPassOk(bool ok)
{
	_passOk = ok;
}

bool	Client::isRegistered() const
{
	return _registered;
}

void	Client::setRegistered(bool registered)
{
	_registered = registered;
}
