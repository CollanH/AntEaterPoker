CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wno-deprecated-declarations -Wno-parentheses $(shell pkg-config --cflags gtk+-3.0)
LIBS     = $(shell pkg-config --libs gtk+-3.0)
BINDIR   = bin
SRCDIR   ?= .

all: $(BINDIR)/poker_server $(BINDIR)/poker_client

$(BINDIR)/poker_server: $(SRCDIR)/poker_server.cpp $(SRCDIR)/network.cpp \
                         $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp $(SRCDIR)/gui_server.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS)

$(BINDIR)/poker_client: $(SRCDIR)/poker_client.cpp $(SRCDIR)/network.cpp \
                         $(SRCDIR)/game.cpp $(SRCDIR)/gui_client.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS)

test:
	$(CXX) -std=c++17 -Wall -o $(BINDIR)/test_game $(SRCDIR)/test_game.cpp $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp
	./$(BINDIR)/test_game
	$(CXX) -std=c++17 -Wall -pthread -o $(BINDIR)/poker_comm $(SRCDIR)/poker_comm.cpp $(SRCDIR)/network.cpp
	./$(BINDIR)/poker_comm

test-gui:
	@echo "GUI smoke test: launching server for 2 seconds"
	timeout 2 ./$(BINDIR)/poker_server || true

clean:
	rm -f $(BINDIR)/poker_server $(BINDIR)/poker_client $(BINDIR)/test_game $(BINDIR)/poker_comm

tar:
	rm -rf /tmp/poker
	mkdir -p /tmp/poker/src /tmp/poker/bin /tmp/poker/doc
	cp README COPYRIGHT INSTALL /tmp/poker/
	cp *.cpp *.hpp *.h /tmp/poker/src/
	cp Makefile /tmp/poker/src/
	cp doc/Poker_UserManual.pdf doc/Poker_SoftwareSpec.pdf /tmp/poker/doc/
	printf 'SRCDIR = src\ninclude src/Makefile\n' > /tmp/poker/Makefile
	tar czf ../Poker_Alpha_src.tar.gz -C /tmp poker/
	rm -rf /tmp/poker
	@echo "Created: ../Poker_Alpha_src.tar.gz"
	@echo "Unpacks into: poker/"

tar-bin:
	rm -rf /tmp/poker
	mkdir -p /tmp/poker/bin /tmp/poker/doc
	cp README COPYRIGHT INSTALL /tmp/poker/
	cp $(BINDIR)/poker_server /tmp/poker/bin/poker_server
	cp $(BINDIR)/poker_client /tmp/poker/bin/poker_client
	cp doc/Poker_UserManual.pdf /tmp/poker/doc/
	tar czf ../Poker_Alpha.tar.gz -C /tmp poker/
	rm -rf /tmp/poker
	@echo "Created: ../Poker_Alpha.tar.gz"
	@echo "Unpacks into: poker/"
