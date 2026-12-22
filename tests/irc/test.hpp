#ifndef TEST_HPP
#define TEST_HPP

#include <string>

// Mini banc de test. Chaque CHECK compte une vérification ; un échec est affiché
// avec son fichier et sa ligne, et les tests continuent.
void	check(bool ok, const char* expr, const char* file, int line);
void	checkEq(const std::string& got, const std::string& want, const char* file, int line);
int		testSummary();	// affiche le total ; renvoie 0 si tout passe, 1 sinon

#define CHECK(cond)			check((cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ(got, want)	checkEq((got), (want), __FILE__, __LINE__)

#endif
