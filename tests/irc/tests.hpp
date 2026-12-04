#ifndef TESTS_HPP
#define TESTS_HPP

// Une fonction par fichier test_*.cpp, appelée par main.cpp.
void	testFakeServer();
void	testClientFields();
void	testMessage();
void	testUtils();
void	testChannel();
void	testDispatch();
void	testLineLimit();
void	testRegistration();
void	testJoin();
void	testPartQuit();
void	testClientDestroyed();
void	testDisconnectWithoutMemory();
void	testPrivmsg();
void	testTopic();
void	testInvite();
void	testKick();
void	testMode();
void	testModeRules();
void	testWho();

#endif
