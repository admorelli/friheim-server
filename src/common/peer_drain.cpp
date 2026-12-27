// Copyright (c) rAthena Dev Teams - Licensed under GNU GPL
// For more information, see LICENCE in the main folder

#include "peer_drain.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "showmsg.hpp"
#include "strlib.hpp"
#include "timer.hpp"

static struct {
	bool enabled = false;
	int32 generation = 1;
	bool draining = false;
	std::string role = "server";
	std::string state_file;
	std::string status_file;
	PeerSessionCountFunc count_func = nullptr;
	bool initialized = false;
} peer_drain;

bool peer_drain_config_read(const char* key, const char* value) {
	if (strcmpi(key, "peer_handoff_enabled") == 0) {
		peer_drain.enabled = config_switch(value) != 0;
	} else if (strcmpi(key, "peer_generation") == 0) {
		peer_drain.generation = atoi(value);
		if (peer_drain.generation < 0)
			peer_drain.generation = 0;
	} else if (strcmpi(key, "peer_state_file") == 0) {
		peer_drain.state_file = value;
	} else if (strcmpi(key, "peer_status_file") == 0) {
		peer_drain.status_file = value;
	} else {
		return false;
	}
	return true;
}

bool peer_drain_enabled(void) {
	return peer_drain.enabled;
}

int32 peer_drain_generation(void) {
	return peer_drain.generation;
}

int32 peer_drain_sessions(void) {
	if (peer_drain.count_func == nullptr)
		return 0;
	int32 sessions = peer_drain.count_func();
	return sessions < 0 ? 0 : sessions;
}

enum e_peer_state peer_drain_state(void) {
	if (!peer_drain.draining)
		return PEER_STATE_ACTIVE;
	return peer_drain_sessions() == 0 ? PEER_STATE_EMPTY : PEER_STATE_DRAINING;
}

bool peer_drain_is_draining(void) {
	return peer_drain.enabled && peer_drain.draining;
}

const char* peer_drain_state_name(enum e_peer_state state) {
	switch (state) {
		case PEER_STATE_ACTIVE: return "active";
		case PEER_STATE_DRAINING: return "draining";
		case PEER_STATE_EMPTY: return "empty";
	}
	return "active";
}

static void peer_drain_write_status(void) {
	if (!peer_drain.enabled || peer_drain.status_file.empty())
		return;

	std::string tmp_file = peer_drain.status_file + ".tmp";
	FILE* fp = fopen(tmp_file.c_str(), "w");
	if (fp == nullptr)
		return;
	fprintf(fp, "role: %s\n", peer_drain.role.c_str());
	fprintf(fp, "generation: %d\n", peer_drain.generation);
	fprintf(fp, "state: %s\n", peer_drain_state_name(peer_drain_state()));
	fprintf(fp, "sessions: %d\n", peer_drain_sessions());
	fclose(fp);
	// Atomic replace: readers never see a half-written status file.
	rename(tmp_file.c_str(), peer_drain.status_file.c_str());
}

void peer_drain_set_draining(bool draining) {
	if (!peer_drain.enabled) {
		ShowWarning("Peer draining is disabled (peer_handoff_enabled: no); ignoring state change.\n");
		return;
	}
	if (peer_drain.draining != draining) {
		peer_drain.draining = draining;
		ShowStatus("Peer %s generation %d is now %s (sessions: %d).\n",
			peer_drain.role.c_str(), peer_drain.generation,
			peer_drain_state_name(peer_drain_state()), peer_drain_sessions());
	}
	peer_drain_write_status();
}

void peer_drain_show_status(void) {
	ShowInfo("Peer %s generation %d: %s, sessions: %d, enabled: %s.\n",
		peer_drain.role.c_str(), peer_drain.generation,
		peer_drain_state_name(peer_drain_state()), peer_drain_sessions(),
		peer_drain.enabled ? "yes" : "no");
}

static void peer_drain_poll_state_file(void) {
	if (peer_drain.state_file.empty())
		return;
	FILE* fp = fopen(peer_drain.state_file.c_str(), "r");
	if (fp == nullptr)
		return;
	char buf[64] = { 0 };
	char* line = fgets(buf, sizeof(buf), fp);
	fclose(fp);
	if (line == nullptr)
		return;
	if (strncmpi(buf, "draining", 8) == 0)
		peer_drain_set_draining(true);
	else if (strncmpi(buf, "active", 6) == 0)
		peer_drain_set_draining(false);
}

static TIMER_FUNC(peer_drain_timer) {
	peer_drain_poll_state_file();
	peer_drain_write_status();
	return 0;
}

void peer_drain_init(const char* role, PeerSessionCountFunc count_func) {
	peer_drain.role = role;
	peer_drain.count_func = count_func;
	if (!peer_drain.enabled || peer_drain.initialized)
		return;
	peer_drain.initialized = true;
	add_timer_func_list(peer_drain_timer, "peer_drain_timer");
	add_timer_interval(gettick() + 1000, peer_drain_timer, 0, 0, 1000);
	peer_drain_poll_state_file();
	peer_drain_write_status();
	ShowStatus("Peer draining enabled: %s generation %d is %s.\n",
		peer_drain.role.c_str(), peer_drain.generation,
		peer_drain_state_name(peer_drain_state()));
}
