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
	rm -rf $(HOME)/tmp_poker_pkg
	mkdir -p $(HOME)/tmp_poker_pkg/src $(HOME)/tmp_poker_pkg/bin $(HOME)/tmp_poker_pkg/doc
	cp README COPYRIGHT INSTALL $(HOME)/tmp_poker_pkg/
	cp *.cpp *.hpp *.h $(HOME)/tmp_poker_pkg/src/
	cp Makefile $(HOME)/tmp_poker_pkg/src/
	cp doc/Poker_UserManual.pdf doc/Poker_SoftwareSpec.pdf $(HOME)/tmp_poker_pkg/doc/
	printf 'SRCDIR = src\ninclude src/Makefile\n' > $(HOME)/tmp_poker_pkg/Makefile
	tar czf ../Poker_Alpha_src.tar.gz -C /tmp poker/
	rm -rf $(HOME)/tmp_poker_pkg
	@echo "Created: ../Poker_Alpha_src.tar.gz"
	@echo "Unpacks into: poker/"

tar-bin:
	rm -rf $(HOME)/tmp_poker_pkg
	mkdir -p $(HOME)/tmp_poker_pkg/bin $(HOME)/tmp_poker_pkg/doc
	cp README COPYRIGHT INSTALL $(HOME)/tmp_poker_pkg/
	cp $(BINDIR)/poker_server $(HOME)/tmp_poker_pkg/bin/poker_server
	cp $(BINDIR)/poker_client $(HOME)/tmp_poker_pkg/bin/poker_client
	cp doc/Poker_UserManual.pdf $(HOME)/tmp_poker_pkg/doc/
	tar czf ../Poker_Alpha.tar.gz -C /tmp poker/
	rm -rf $(HOME)/tmp_poker_pkg
	@echo "Created: ../Poker_Alpha.tar.gz"
	@echo "Unpacks into: poker/"
