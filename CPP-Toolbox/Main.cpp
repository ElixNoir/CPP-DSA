
int main () {
    /*
	bool run_server_once(Networking::Replicator& server_rep, Networking::ErrorInfo& error) {
		using namespace Networking;

		SocketHandle listener = SocketHandle::create_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP, error);
		if (!listener) return false;

		if (!listener.set_reuse_address(true, error)) return false;
		if (!listener.bind(SocketAddress::any_ipv4(7777), error)) return false;
		if (!listener.listen(SOMAXCONN, error)) return false;

		SocketAddress client_addr;
		SocketHandle client = listener.accept(client_addr, error);
		if (!client) return false;

		// Flush accumulated object constructions / method calls to the newly connected client
		return server_rep.flush([&](std::span<const std::byte> packet, ErrorInfo& err) {
			return client.send_packet(packet, err);
		}, error);
	}

	bool run_client_once(Networking::Replicator& client_rep, Networking::ErrorInfo& error) {
		using namespace Networking;

		SocketHandle conn = SocketHandle::create_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP, error);
		if (!conn) return false;

		if (!conn.connect(SocketAddress::loopback_ipv4(7777), error)) return false;

		std::vector<std::byte> rx_buffer;
		if (!conn.receive_packet(rx_buffer, error)) return false;

		return client_rep.receive(rx_buffer, error);
	}
     */
    return 0;
}