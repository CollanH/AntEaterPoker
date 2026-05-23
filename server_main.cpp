#include "network.hpp"

int main() {
	Server server(5);
	if (!server.init(8080)) {
		return 1;
	}

	GameState state{};
	state.phase = PREFLOP;
	state.num_players = 0;
	server.update_game_state(state);

	server.accept_mode();
	server.stop();
	return 0;
}
