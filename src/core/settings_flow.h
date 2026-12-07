#pragma once

// Settings shared by startup and pause, including the account tab and its code.
#include "core/startup_flow.h"

bool update_settings_flow(startup_flow_state& state, const input_state& input,
    const menu_pointer& pointer, const startup_catalog& catalog,
    const online_menu_status& online, startup_menu_result& result);
render_startup_menu render_settings_flow(const startup_flow_state& state,
    const startup_catalog& catalog, const text_assets& text, const online_menu_status& online);
