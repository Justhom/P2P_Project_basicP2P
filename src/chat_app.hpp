#pragma once

#include <memory>
#include <thread>
#include <iostream>
#include <atomic>

#include "p2p_protocol.hpp"  // ParsedLine, make_CHAT, MsgIdLRU
#include "node_core.hpp"

class ChatApp {
public:
    explicit ChatApp(std::shared_ptr<Node> node)
        : node_(std::move(node))
        , seen_(1000)
        , stop_(false)
    {
        // 1) Enregistrer le handler côté P2P pour les messages "CHAT"
        std::weak_ptr<Node> weak_node = node_;
        node_->register_app_handler("CHAT",
            [this, weak_node](const ParsedLine& p,
                              const std::string& raw,
                              std::shared_ptr<Session> src)
        {
            this->on_chat_message(p, raw, std::move(src), weak_node);
        });

        // 2) Lancer un thread d'input local pour émettre des messages
        input_thread_ = std::thread([this]() { this->run_input_loop(); });
    }

    ~ChatApp() {
        stop_ = true;
        if (input_thread_.joinable()) {
            // Si std::cin est bloquant, on ne peut pas l'interrompre proprement,
            // mais en pratique, tu interrompras avec Ctrl+C.
            input_thread_.join();
        }
    }

private:
    void on_chat_message(const ParsedLine& p,
                         const std::string& raw,
                         std::shared_ptr<Session> src,
                         std::weak_ptr<Node> weak_node)
    {
        if (p.fields.size() < 4) return;
        const std::string& msg_id      = p.fields[0];
        const std::string& sender_id   = p.fields[1];
        const std::string& sender_name = p.fields[2];
        const std::string& payload     = p.fields[3];

        // Déduplication
        if (seen_.seen_or_insert(msg_id)) return;

        // Affichage local
        std::cout << "[" << sender_name << "] " << payload << "\n";

        // Relay vers les autres pairs
        if (auto node = weak_node.lock()) {
            node->broadcast(raw, src);
        }
    }

        // -------------------------
    // Envoi d'un message de chat (commande locale)
    // -------------------------
    void send_chat(const std::string& text) {
        auto node = node_;
        if (!node) return;

        // Construire un message CHAT
        std::string msg = make_CHAT(
            gen_msg_id(),
            node->node_id(),
            node->name(),
            text
        );

        // Marquer comme vu + afficher côté local, comme si on recevait nous-même
        if (auto parsed = parse_line(msg)) {
            if (parsed->type == "CHAT" && parsed->fields.size() >= 4) {
                const std::string& msg_id  = parsed->fields[0];
                const std::string& payload = parsed->fields[3];
                seen_.seen_or_insert(msg_id);
                std::cout << "[" << node->name() << "] " << payload << "\n";
            }
        }

        // Diffuser aux pairs
        node->broadcast(msg);
    }


       // -------------------------
    // Boucle d'input locale = interpréteur de commandes
    // -------------------------
    void run_input_loop() {
        while (!stop_) {
            std::string line;
            if (!std::getline(std::cin, line)) {
                // EOF ou erreur sur stdin -> on arrête
                break;
            }

            // Trim simple
            if (line.empty()) continue;

            // Parsing commande : premier mot = commande, le reste = arguments
            std::istringstream iss(line);
            std::string cmd;
            if (!(iss >> cmd)) {
                continue; // ligne vide ou espaces
            }
            std::string args;
            std::getline(iss, args);
            if (!args.empty() && args[0] == ' ') {
                args.erase(0, 1); // enlever l'espace initial
            }

            // Normaliser la commande en minuscule
            std::transform(cmd.begin(), cmd.end(), cmd.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            if (cmd == "chat") {
                if (args.empty()) {
                    std::cout << "(usage) chat <message>\n";
                    continue;
                }
                send_chat(args);
            } else {
                std::cout << "Commande inconnue: " << cmd
                          << " (ex: chat <message>)\n";
            }
        }
    }

private:
    std::shared_ptr<Node> node_;
    MsgIdLRU seen_;
    std::thread input_thread_;
    std::atomic<bool> stop_;
};
