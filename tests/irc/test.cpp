#include "test.hpp"

#include <iostream>

static int	g_checks = 0;
static int	g_failures = 0;

// Rend visibles les fins de ligne IRC : "\r\n" s'affiche \r\n au lieu de sauter une ligne.
static std::string	visible(const std::string& text)
{
	std::string	out;

	for (std::string::size_type i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\r')
			out += "\\r";
		else if (text[i] == '\n')
			out += "\\n";
		else
			out += text[i];
	}
	return out;
}

void	check(bool ok, const char* expr, const char* file, int line)
{
	++g_checks;
	if (ok)
		return;
	++g_failures;
	std::cout << "ECHEC " << file << ":" << line << " : " << expr << std::endl;
}

void	checkEq(const std::string& got, const std::string& want, const char* file, int line)
{
	++g_checks;
	if (got == want)
		return;
	++g_failures;
	std::cout << "ECHEC " << file << ":" << line << std::endl;
	std::cout << "  attendu : " << visible(want) << std::endl;
	std::cout << "  obtenu  : " << visible(got) << std::endl;
}

int	testSummary()
{
	std::cout << g_checks << " vérifications, " << g_failures << " échec";
	if (g_failures > 1)
		std::cout << "s";
	std::cout << std::endl;
	if (g_failures == 0)
		return 0;
	return 1;
}
