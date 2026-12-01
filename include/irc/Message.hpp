#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <string>
#include <vector>

// Une ligne IRC découpée. "PRIVMSG #chan :hello world" donne la commande "PRIVMSG"
// et deux paramètres : "#chan" et "hello world".
class Message
{
public:
	Message();
	Message(const std::string& line);
	Message(const Message& other);
	Message&	operator=(const Message& other);
	~Message();

	const std::string&				getCommand() const;	// en majuscules ; "" si la ligne est vide
	const std::vector<std::string>&	getParams() const;

private:
	std::string					_command;
	std::vector<std::string>	_params;
};

#endif
