"""The Unofficial Patch 12.0 loader's fixes, done at instruction sites (SITE_HOOKS, in AntiStatic
since v0.2.67). Each: (module, address at the module's own base, name in
port/up_*.c as site_<name>, [other addresses it may go on at]). Addresses only."""
V, C, E = 'Vampire/dlls/vampire.dll', 'Vampire/cl_dlls/client.dll', 'Bin/engine.dll'
SITES = [
    # vtmb-tweaks (c6): corpses, weapons, ragdolls, tracers, field of view
    (V, 0x1032C400, 'corpse_no_fade', [0x1032C429]),
    (V, 0x10265D72, 'corpse_fade_rats', []),
    (V, 0x1032BA84, 'npc_drop_all', []),
    (V, 0x10154E93, 'ragdoll_debris', []),
    (V, 0x1032D142, 'stack_drop_one', [0x1032D16F]),
    (V, 0x1017788C, 'stack_switch', []),
    (V, 0x1017724E, 'stack_pickup', []),
    (V, 0x100D2DC1, 'fov_set', []),
    (V, 0x10239E01, 'fov_zoom_out', []),
    (C, 0x10040998, 'no_tracers', [0x10040A4F]),
    # history-stat-reset-fix, protean-improved (port/up_fixes.c)
    (V, 0x100D6DD8, 'history_set', []),
    (V, 0x100D6DEB, 'history_clear', []),
    (V, 0x10206AD1, 'history_same', [0x10206AD9, 0x10206BCF]),
    (V, 0x1016C558, 'warform_flag', []),
    (V, 0x1033E9BE, 'frenzy_keep', [0x1033E9D4]),
    (V, 0x101F9177, 'warform_shadow', [0x101F8FA3]),
    (V, 0x103510D7, 'warform_same', [0x103510DF, 0x10351131]),
    (V, 0x101E56E0, 'warform_target', []),
    (V, 0x101E5B30, 'warform_target', []),
    (V, 0x1033ED73, 'warform_skip', [0x1033ED9E]),
    (C, 0x1019DA7D, 'filter_load', [0x1019DA81, 0x1019DACD]),
    # griffith-frenzy-werewolf-fix (port/up_fixes.c)
    (V, 0x1016C5BE, 'wolf_watch', []),
    (V, 0x1026AD63, 'wolf_trace', []),
    (V, 0x1026EB35, 'wolf_trace', []),
    (V, 0x102A9AEB, 'wolf_trace', []),
    (V, 0x102E362C, 'wolf_trace', []),
    (V, 0x102E38A3, 'wolf_trace', []),
    (V, 0x103CBB55, 'wolf_trace', []),
    (V, 0x103CBC4E, 'wolf_trace', []),
    (V, 0x103CBD2F, 'wolf_trace', []),
    (V, 0x1026E840, 'wolf_ground', []),
    # a sign's or note's text, just read (port/prompts.c): block and label
    (C, 0x10061CE0, 'sign_text', []),
    (C, 0x10061F8B, 'sign_text', []),
    # wide screens (port/up_widescreen.c)
    (E, 0x2007A440, 'proj_aspect', [0x2007A452]),
    (E, 0x200FC8A7, 'any_mode', [0x200FC8CB]),
    (E, 0x200FC8F8, 'own_modes', []),
    # the character sheet's figure (port/up_ui.c; the rest of the screens: ui_sites.py)
    (C, 0x1018B8CD, 'figure_width', []),
    (C, 0x1018B8EB, 'figure_place', []),
    (C, 0x10191FCD, 'hor_plus', [0x10191FE3]),
    # the cutscene's black bars (port/menus.c)
    (C, 0x101A06C3, 'cinematic_bars', []),
]
