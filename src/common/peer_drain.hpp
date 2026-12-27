// Copyright (c) rAthena Dev Teams - Licensed under GNU GPL
// For more information, see LICENCE in the main folder

#ifndef PEER_DRAIN_HPP
#define PEER_DRAIN_HPP

#include "cbasetypes.hpp"

// Optional blue/green peer draining (slice 1: state + session counts).
//
// Disabled by default. When enabled, each login/char/map process knows
// its generation and whether it is ACTIVE (accepting new player
// sessions) or DRAINING (existing sessions continue untouched, new
// player sessions are refused at the login/char boundary). A process
// that is DRAINING with zero sessions reports EMPTY.
//
// The state can be flipped at runtime through the console commands
// server:drain / server:active, or by writing "active" / "draining"
// to peer_state_file (polled once per second), which is how an
// orchestrator or gateway drives a blue/green deploy without a
// restart. When peer_status_file is set, a small status file with
// role, generation, state and session count is rewritten atomically
// once per second so the orchestrator can wait for EMPTY.
//
// This does not move live sessions between peers; that is a later
// slice. A gateway in front (TLS, account tickets, realm routing)
// remains responsible for sending new logins to the ACTIVE peer.

enum e_peer_state {
	PEER_STATE_ACTIVE,
	PEER_STATE_DRAINING,
	PEER_STATE_EMPTY,
};

typedef int32 (*PeerSessionCountFunc)(void);

// Config keys (same names in login/char/map config files):
//   peer_handoff_enabled: no (default) / yes
//   peer_generation: integer generation id of this process (default 1)
//   peer_state_file: path polled for "active"/"draining" (default: none)
//   peer_status_file: path for the status file (default: none)
// Returns true when the key was a peer key and has been handled.
bool peer_drain_config_read(const char* key, const char* value);

// Call once during server init, after the config file has been read.
void peer_drain_init(const char* role, PeerSessionCountFunc count_func);

bool peer_drain_enabled(void);
bool peer_drain_is_draining(void); // enabled and not ACTIVE
enum e_peer_state peer_drain_state(void);
int32 peer_drain_generation(void);
int32 peer_drain_sessions(void);
const char* peer_drain_state_name(enum e_peer_state state);

// Runtime state changes (console commands / orchestrator).
void peer_drain_set_draining(bool draining);
void peer_drain_show_status(void);

#endif /* PEER_DRAIN_HPP */
