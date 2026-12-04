#include "test.hpp"
#include "tests.hpp"

#include <string>

#include "irc/utils.hpp"

// Fonctions de texte : minuscules, liste à virgules, validité d'un pseudo et d'un nom de canal.
void	testUtils()
{
	CHECK_EQ(toLower("#ChAn-1"), "#chan-1");

	CHECK(splitList("#a,#b").size() == 2);
	CHECK_EQ(splitList("#a,#b")[1], "#b");
	CHECK(splitList("#a,,#b,").size() == 2);					// éléments vides ignorés
	CHECK(splitList("").empty());
	CHECK(splitList(",").empty());

	CHECK(splitListKeepEmpty("#a,,#b").size() == 3);			// éléments vides gardés : chacun garde son rang
	CHECK_EQ(splitListKeepEmpty("#a,,#b")[1], "");
	CHECK_EQ(splitListKeepEmpty("#a,,#b")[2], "#b");
	CHECK_EQ(splitListKeepEmpty(",secret")[1], "secret");
	CHECK(splitListKeepEmpty("").size() == 1);

	CHECK(isValidNick("alice"));
	CHECK(isValidNick("a"));
	CHECK(isValidNick("a-1"));
	CHECK(isValidNick("[bot]_^{|}\\`"));
	CHECK(isValidNick(std::string(30, 'a')));					// 30 caractères au plus
	CHECK(!isValidNick(std::string(31, 'a')));
	CHECK(!isValidNick(""));
	CHECK(!isValidNick("1abc"));								// ni chiffre ni '-' en premier
	CHECK(!isValidNick("-abc"));
	CHECK(!isValidNick("al!ce"));
	CHECK(!isValidNick("al@ce"));
	CHECK(!isValidNick("#chan"));
	CHECK(!isValidNick("a b"));

	CHECK(isValidChannelName("#a"));
	CHECK(isValidChannelName("#" + std::string(49, 'a')));		// 50 caractères au plus
	CHECK(!isValidChannelName("#" + std::string(50, 'a')));
	CHECK(!isValidChannelName("#"));
	CHECK(!isValidChannelName("chan"));
	CHECK(!isValidChannelName("#a b"));
	CHECK(!isValidChannelName("#a,b"));
	CHECK(!isValidChannelName("#a\a"));
	CHECK(!isValidChannelName("#a\x1b[31m"));					// aucun caractère de contrôle
	CHECK(!isValidChannelName(std::string("#a\0b", 4)));
	CHECK(!isValidChannelName("#a\x7f"));
	CHECK(isValidChannelName("#caf\xc3\xa9"));					// les accents (UTF-8) restent permis

	CHECK(isValidUser("alice"));
	CHECK(isValidUser("~al.ice-42_"));
	CHECK(isValidUser(std::string(30, 'a')));					// 30 caractères au plus
	CHECK(!isValidUser(std::string(31, 'a')));
	CHECK(!isValidUser(""));
	CHECK(!isValidUser("root@irc.42.fr"));						// '@' et '!' forgeraient un faux préfixe
	CHECK(!isValidUser("al!ce"));
	CHECK(!isValidUser("al\x01" "ce"));							// aucun caractère de contrôle
}
