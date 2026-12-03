#ifndef UTILS_HPP
#define UTILS_HPP

#include <string>
#include <vector>

// Petites fonctions de texte utilisées par les commandes IRC.

// Met en minuscules (ASCII seulement). Sert à comparer sans tenir compte de la casse :
// "Alice" et "alice" sont le même pseudo, "#Chan" et "#chan" le même canal.
std::string					toLower(const std::string& text);

// Coupe "#a,#b,#c" sur les virgules. Les éléments vides sont ignorés.
std::vector<std::string>	splitList(const std::string& list);

// Pareil, mais les éléments vides sont gardés, pour que chacun garde son rang :
// "a,,b" donne "a", "", "b" ; une liste vide donne un seul élément vide.
std::vector<std::string>	splitListKeepEmpty(const std::string& list);

// 1 à 30 caractères ; une lettre ou un caractère spécial en premier ;
// ensuite les chiffres et '-' sont aussi admis.
bool						isValidNick(const std::string& nick);

// Commence par '#', 2 à 50 caractères, sans espace, virgule ni caractère de contrôle.
bool						isValidChannelName(const std::string& name);

// Le nom donné par USER : 1 à 30 caractères, sans espace ni caractère de contrôle,
// et sans '!' ni '@', qui séparent les parties du préfixe "nick!user@host".
bool						isValidUser(const std::string& user);

#endif
