#include "test.hpp"
#include "tests.hpp"

int	main()
{
	testFakeServer();
	testClientFields();
	testMessage();
	testUtils();
	testChannel();
	testDispatch();
	testLineLimit();
	testRegistration();
	testJoin();
	testPartQuit();
	testPrivmsg();
	testTopic();
	testInvite();
	testKick();
	testMode();
	testModeRules();
	testWho();
	return testSummary();
}
