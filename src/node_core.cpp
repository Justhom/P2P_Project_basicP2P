
#include "chat_app.hpp"



// -------------------------
// Parsing CLI minimal
// -------------------------
struct Args {
    std::string name = "node";
    uint16_t listen = 0;
    std::vector<std::pair<std::string, uint16_t>> peers;
};

static std::optional<Args> parse_args(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        std::string s = argv[i];
        if (s == "--listen" && i+1 < argc) {
            a.listen = static_cast<uint16_t>(std::stoi(argv[++i]));
        } else if (s == "--name" && i+1 < argc) {
            a.name = argv[++i];
        } else if (s == "--peer" && i+1 < argc) {
            std::string hp = argv[++i];
            auto pos = hp.find(':');
            if (pos == std::string::npos) return std::nullopt;
            std::string h = hp.substr(0, pos);
            uint16_t p = static_cast<uint16_t>(std::stoi(hp.substr(pos+1)));
            a.peers.emplace_back(std::move(h), p);
        } else {
            std::cerr << "Unknown arg: " << s << "\n";
            return std::nullopt;
        }
    }
    if (a.listen == 0) {
        std::cerr << "Usage: node_chat --listen <port> [--name X] [--peer host:port]...\n";
        return std::nullopt;
    }
    return a;
}

// -------------------------
// main()
// -------------------------
int main(int argc, char** argv) {
    auto args = parse_args(argc, argv);
    if (!args) return 1;

    try {
        asio::io_context io;

        auto node = std::make_shared<Node>(io, args->name, args->listen, args->peers);

        // On branche ici la logique métier "chat"
        ChatApp chat(node);

        node->start();

        io.run(); // boucle Asio (réseau)

    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 2;
    }
    return 0;
}
