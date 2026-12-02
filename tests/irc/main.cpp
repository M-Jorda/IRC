#include "test.hpp"
#include "tests.hpp"

int	main()
{
	testFakeServer();
	testClientFields();
	testMessage();
	testUtils();
	return testSummary();
}
