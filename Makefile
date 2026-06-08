CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wno-deprecated-declarations -Wno-parentheses $(shell pkg-config --cflags gtk+-3.0)
LIBS     = $(shell pkg-config --libs gtk+-3.0)
BINDIR   = bin
SRCDIR   ?= .
PKGDIR   = $(HOME)/tmp_poker_build/poker

all: $(BINDIR)/poker_server $(BINDIR)/poker_client

$(BINDIR)/poker_server: $(SRCDIR)/poker_server.cpp $(SRCDIR)/network.cpp \
                         $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp $(SRCDIR)/gui_server.cpp \
                         $(SRCDIR)/bot.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS)

$(BINDIR)/poker_client: $(SRCDIR)/poker_client.cpp $(SRCDIR)/network.cpp \
                         $(SRCDIR)/game.cpp $(SRCDIR)/gui_client.cpp
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LIBS)

test:
	$(CXX) -std=c++17 -Wall -o $(BINDIR)/test_game $(SRCDIR)/test_game.cpp $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp
	./$(BINDIR)/test_game
	$(CXX) -std=c++17 -Wall -o $(BINDIR)/test_bot $(SRCDIR)/test_bot.cpp $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp $(SRCDIR)/bot.cpp
	./$(BINDIR)/test_bot
	$(MAKE) test-comm

test-comm:
	$(CXX) -std=c++17 -Wall -pthread -o $(BINDIR)/poker_comm $(SRCDIR)/poker_comm.cpp $(SRCDIR)/network.cpp
	./$(BINDIR)/poker_comm

test-text:
	$(CXX) -std=c++17 -Wall -o $(BINDIR)/poker_textui $(SRCDIR)/poker_textui.cpp $(SRCDIR)/game.cpp $(SRCDIR)/deck.cpp $(SRCDIR)/bot.cpp
	./$(BINDIR)/poker_textui

test-gui:
	@echo "GUI smoke test: launching server for 2 seconds"
	./$(BINDIR)/poker_server &  SERVER_PID=$$!; sleep 2; kill $$SERVER_PID 2>/dev/null || true

clean:
	rm -f $(BINDIR)/poker_server $(BINDIR)/poker_client $(BINDIR)/test_game $(BINDIR)/test_bot $(BINDIR)/poker_comm $(BINDIR)/poker_textui

tar:
	rm -rf $(HOME)/tmp_poker_build
	mkdir -p $(PKGDIR)/src $(PKGDIR)/bin $(PKGDIR)/doc
	cp README COPYRIGHT INSTALL $(PKGDIR)/
	cp *.cpp *.hpp *.h $(PKGDIR)/src/
	cp Makefile $(PKGDIR)/src/
	cp -r pokerCards $(PKGDIR)/
	cp doc/Poker_UserManual.pdf doc/Poker_SoftwareSpec.pdf $(PKGDIR)/doc/
	printf 'SRCDIR = src\ninclude src/Makefile\n' > $(PKGDIR)/Makefile
	tar czf ../Poker_V1.0_src.tar.gz -C $(HOME)/tmp_poker_build poker/
	rm -rf $(HOME)/tmp_poker_build
	@echo "Created: ../Poker_V1.0_src.tar.gz"
	@echo "Unpacks into: poker/"

tar-bin:
	rm -rf $(HOME)/tmp_poker_build
	mkdir -p $(PKGDIR)/bin $(PKGDIR)/doc
	cp README COPYRIGHT INSTALL $(PKGDIR)/
	cp $(BINDIR)/poker_server $(PKGDIR)/bin/poker_server
	cp $(BINDIR)/poker_client $(PKGDIR)/bin/poker_client
	cp -r pokerCards $(PKGDIR)/
	cp doc/Poker_UserManual.pdf $(PKGDIR)/doc/
	tar czf ../Poker_V1.0.tar.gz -C $(HOME)/tmp_poker_build poker/
	rm -rf $(HOME)/tmp_poker_build
	@echo "Created: ../Poker_V1.0.tar.gz"
	@echo "Unpacks into: poker/"
