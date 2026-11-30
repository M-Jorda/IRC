NAME		= run_tests

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98 -g
CPPFLAGS	= -Ifakes -I../../include

SRCS		= $(wildcard *.cpp fakes/network/*.cpp ../../src/irc/*.cpp ../../src/irc/commands/*.cpp) \
			  ../../src/network/Client.cpp
HDRS		= $(wildcard *.hpp fakes/network/*.hpp ../../include/irc/*.hpp ../../include/network/*.hpp)

all: $(NAME)

$(NAME): $(SRCS) $(HDRS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(SRCS) -o $(NAME)

test: $(NAME)
	./$(NAME)

leaks: $(NAME)
	valgrind --quiet --leak-check=full --error-exitcode=1 ./$(NAME)

clean:
	rm -f $(NAME)

.PHONY: all test leaks clean
