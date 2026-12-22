#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <cstddef>
#include <set>
#include <string>
#include <vector>

class Client;

// Un canal : qui est dedans, qui est opérateur, qui est invité, le sujet et les modes.
// Le canal ne possède aucun Client : il garde des pointeurs vers les Client rangés dans
// Server. C'est sans danger car un Client ne change pas d'adresse tant qu'il est connecté
// (Q-2), à condition d'appeler remove() avant qu'il soit détruit.
class Channel
{
public:
	Channel();
	Channel(const std::string& name);
	Channel(const Channel& other);
	Channel&	operator=(const Channel& other);
	~Channel();

	const std::string&			getName() const;
	const std::string&			getTopic() const;
	void						setTopic(const std::string& topic);
	const std::string&			getKey() const;				// "" = pas de clé
	void						setKey(const std::string& key);
	std::size_t					getLimit() const;			// 0 = pas de limite
	void						setLimit(std::size_t limit);
	bool						isInviteOnly() const;
	void						setInviteOnly(bool on);
	bool						isTopicRestricted() const;
	void						setTopicRestricted(bool on);

	bool						isMember(const Client* client) const;
	bool						isOperator(const Client* client) const;
	bool						isInvited(const Client* client) const;
	bool						isEmpty() const;
	std::size_t					memberCount() const;
	const std::vector<Client*>&	getMembers() const;			// dans l'ordre d'arrivée

	void						addMember(Client* client);		// sans effet s'il est déjà membre ; efface son invitation
	void						addOperator(Client* client);
	void						removeOperator(Client* client);
	void						addInvited(Client* client);
	void						remove(Client* client);			// le retire des membres, des opérateurs et des invités

	void						broadcast(const std::string& msg, const Client* except) const;	// except = NULL : à tous
	// "@alice bob" : les pseudos de count membres au plus, à partir du rang first.
	std::string					namesList(std::size_t first, std::size_t count) const;
	std::string					modeString(bool showKey) const;	// "+itkl pw 10" ; clé remplacée par "*" si !showKey

private:
	std::string				_name;
	std::string				_topic;
	std::string				_key;				// mode k
	std::size_t				_limit;				// mode l
	bool					_inviteOnly;		// mode i
	bool					_topicRestricted;	// mode t : seuls les opérateurs changent le sujet

	std::vector<Client*>	_members;			// un vector : l'ordre d'arrivée sert à l'affichage
	// Ces deux ensembles servent seulement à répondre « oui ou non » : le canal n'écrit
	// jamais à un client à travers eux, d'où le const.
	std::set<const Client*>	_operators;
	std::set<const Client*>	_invited;
};

#endif
