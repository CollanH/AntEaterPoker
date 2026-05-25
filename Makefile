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
	rm -rf /tmp/AnteaterPoker
	mkdir -p /tmp/AnteaterPoker/src /tmp/AnteaterPoker/bin /tmp/AnteaterPoker/doc
	cp README COPYRIGHT INSTALL /tmp/AnteaterPoker/
	cp *.cpp *.hpp *.h /tmp/AnteaterPoker/src/
	cp Makefile /tmp/AnteaterPoker/src/
	cp ../doc/Poker_UserManual.pdf ../doc/Poker_SoftwareSpec.pdf /tmp/AnteaterPoker/doc/
	printf 'SRCDIR = src\ninclude src/Makefile\n' > /tmp/AnteaterPoker/Makefile
	tar czf ../Poker_Alpha.src.tar.gz -C /tmp AnteaterPoker/
	rm -rf /tmp/AnteaterPoker
	@echo "Created: ../Poker_Alpha.src.tar.gz"
	@echo "Unpacks into: AnteaterPoker/"

tar-bin:
	rm -rf /tmp/AnteaterPoker
	mkdir -p /tmp/AnteaterPoker/bin /tmp/AnteaterPoker/doc
	cp README COPYRIGHT INSTALL /tmp/AnteaterPoker/
	cp $(BINDIR)/poker_server $(BINDIR)/poker_client /tmp/AnteaterPoker/bin/
	cp ../doc/Poker_UserManual.pdf /tmp/AnteaterPoker/doc/
	tar czf ../Poker_Alpha.tar.gz -C /tmp AnteaterPoker/
	rm -rf /tmp/AnteaterPoker
	@echo "Created: ../Poker_Alpha.tar.gz"
	@echo "Unpacks into: AnteaterPoker/"
