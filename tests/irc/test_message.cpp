#include "test.hpp"
#include "tests.hpp"

#include "irc/Message.hpp"

// Message : une ligne reçue devient une commande en majuscules et une liste de paramètres.
void	testMessage()
{
	Message	a("PRIVMSG #chan :hello world");
	CHECK_EQ(a.getCommand(), "PRIVMSG");
	CHECK(a.getParams().size() == 2);
	CHECK_EQ(a.getParams()[0], "#chan");
	CHECK_EQ(a.getParams()[1], "hello world");

	CHECK_EQ(Message("join #a").getCommand(), "JOIN");			// minuscules acceptées

	Message	b(":nick!user@host NICK bob");						// préfixe ignoré
	CHECK_EQ(b.getCommand(), "NICK");
	CHECK(b.getParams().size() == 1);
	CHECK_EQ(b.getParams()[0], "bob");

	Message	c("  MODE   #c   +k   key  ");						// espaces multiples
	CHECK_EQ(c.getCommand(), "MODE");
	CHECK(c.getParams().size() == 3);
	CHECK_EQ(c.getParams()[2], "key");

	Message	d("TOPIC #c :");									// dernier paramètre vide mais présent
	CHECK(d.getParams().size() == 2);
	CHECK_EQ(d.getParams()[1], "");

	Message	e("PRIVMSG bob ::)");								// seul le premier ':' est retiré
	CHECK_EQ(e.getParams()[1], ":)");

	CHECK(Message("USER a 0 * :Real Name").getParams().size() == 4);

	CHECK_EQ(Message("").getCommand(), "");						// lignes sans commande
	CHECK_EQ(Message("    ").getCommand(), "");
	CHECK_EQ(Message(":prefixseul").getCommand(), "");
	CHECK(Message("").getParams().empty());

	Message	f("PRIVMSG bob :hi\r\nQUIT");						// rien après un \r ou un \n
	CHECK(f.getParams().size() == 2);
	CHECK_EQ(f.getParams()[1], "hi");
}
