#include <iostream>
#include "network.hpp"

int main() {
	Client cl;
	if (!cl.init(8080, "127.0.0.1")) {
		return 1;
	}

	std::string line;
	if (cl.recv_line(line)) {
		std::cout << line << "\n";
	}

	cl.send_line("GET_STATE");
	if (cl.recv_line(line)) {
		std::cout << line << "\n";
	}

	cl.stop();
	return 0;
}
