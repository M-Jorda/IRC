#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <cstddef>
#include <string>

// La fiche d'un client connecté. Server la range dans un std::map<int, Client> (clé = fd) :
// son adresse mémoire ne change pas tant que le client est connecté, les canaux peuvent
// donc garder des Client* (Q-2, B-2).
// Copiable sans danger (map::insert range une copie) : le destructeur NE ferme PAS le fd,
// c'est Server qui le ferme quand le client part (Q-3).
class Client
{
public:
	Client();
	Client(int fd, const std::string& host);
	Client(const Client& other);
	Client&	operator=(const Client& other);
	~Client();

	// ---- Pour la moitié B ----
	int					getFd() const;
	const std::string&	getHost() const;		// "127.0.0.1", "0::1"… jamais de ':' en tête (A-3)
	void				queue(const std::string& msg);	// une ligne, déjà terminée par "\r\n" ; coupée à 512 octets

	// ---- Réservé à Server (moitié A) ----
	void				appendInput(const char* data, std::size_t len);
	bool				extractLine(std::string& line);	// une ligne complète, sans "\r\n"
	bool				inputOverflow() const;
	bool				hasOutput() const;
	const std::string&	getOutput() const;
	void				consumeOutput(std::size_t len);
	void				markClosing();	// partir après avoir envoyé ce qui reste
	void				kill();			// partir tout de suite, sans rien envoyer
	bool				isClosing() const;
	bool				isDead() const;

	// ---- Champs de la moitié B : ce que la logique IRC retient sur chaque client ----
	const std::string&	getNick() const;
	void				setNick(const std::string& nick);
	const std::string&	getUser() const;
	void				setUser(const std::string& user);
	const std::string&	getRealname() const;
	void				setRealname(const std::string& realname);
	bool				isPassOk() const;		// le bon mot de passe a été donné (PASS)
	void				setPassOk(bool ok);
	bool				isRegistered() const;	// PASS + NICK + USER acceptés : le client peut tout faire
	void				setRegistered(bool registered);

private:
	int			_fd;
	std::string	_host;
	std::string	_inBuf;		// octets reçus, pas encore découpés en lignes
	std::string	_outBuf;	// octets à envoyer quand poll dira POLLOUT
	bool		_closing;	// Server le retirera dès que _outBuf sera vide
	bool		_dead;		// connexion inutilisable : plus rien à envoyer

	// Moitié B. Vides et false tant que le client n'a rien envoyé.
	std::string	_nick;
	std::string	_user;
	std::string	_realname;
	bool		_passOk;
	bool		_registered;
};

#endif
