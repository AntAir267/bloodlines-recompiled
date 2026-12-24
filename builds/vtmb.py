"""Vampire: Bloodlines 1.2, as installed. Addresses and hashes only."""
NAME = 'vtmb-1.2'
NORETURN_IMPORTS = ['ExitProcess', 'ExitThread', 'TerminateProcess']
EXTRA_ENTRIES = [0x1e149e90, 0x1e167ec0, 0x3bad610]
NOT_ENTRIES = []
JUMP_TABLES = {}
# port/launcher.c at the start program's entry (tools/startexe.py); port/videomem.c; port/zlib.c (zlib1.dll's exports); port/packfind.c
HOOKS = {0x4013d7: 'launcher', 0x3646250: 'texture_memory',
         0x10005810: 'z_inflate_init', 0x10005950: 'z_inflate', 0x10006db0: 'z_inflate_end', 0x10009050: 'z_uncompress',
         0x3087c40: 'pack_find', 0x3d9c870: 'font_name', 0x1e1527f0: 'py_run', 0x38f4000: 'vpanel_solve', 0x2010c390: 'overlay_paint', 0x3c63c70: 'dialog_answer', 0x3c778a0: 'menu_items', 0x3c75eb0: 'menu_label', 0x3c77610: 'menu_press', 0x3da9ed0: 'translucents'}
MODULES = [
    dict(file='vtmb-start.exe', sha256='1b5ec0fa9e44207494391e571438291d309a0116d56a00c5c807f5561d72993f', base=None, load='start'),
    dict(file='Bin/zlib1.dll', sha256='8aaf9e851021d1afab9e2b93c9e796d37dd31c114a76476e6c00bd8931ee9446', base=None, load='loadlibrary'),
    dict(file='Bin/tier0.dll', sha256='0ae990d9f49a1fb67192700440b967d90113e9f811eb0e1937dc6faa52ea0cfb', base=0x3000000, load='loadlibrary'),
    dict(file='Bin/vstdlib.dll', sha256='75778ca72bcaca98f9606aab087b5aee3171a6749a96e7789d7598e9f9825f32', base=0x3050000, load='loadlibrary'),
    dict(file='Bin/FileSystem_Stdio.dll', sha256='ff69aa1ada4bcef2c5fb2277502718fb45ea0d7429f9240b9472eb62753a6194', base=0x3080000, load='loadlibrary'),
    dict(file='Bin/launcher.dll', sha256='3dda6800ce90f3392d507f116ac854b54e3cff856b84f817b395a95d4c750e00', base=0x30c0000, load='loadlibrary'),
    dict(file='Bin/engine.dll', sha256='9d00b2c1e5edbad052fb0b514634ba54574666e12d1b408c46ce141d51ed2313', base=None, load='loadlibrary'),
    dict(file='Bin/MaterialSystem.dll', sha256='e7e694c75843c1cc2af360b3606ef55cd0558ae445c9fc087e56fdf3816cdc9b', base=0x30f0000, load='loadlibrary'),
    dict(file='Bin/StudioRender.dll', sha256='13d56ce90de2c5faedc0df26d36b24e90f30eded5055625f616cd97e301e124b', base=0x33a0000, load='loadlibrary'),
    dict(file='Bin/shaderapidx9.dll', sha256='b939d0469e1e7b09a53fd8ea0d84b218042e1cf64f62db58a56ff2a5bb924c7b', base=0x3620000, load='loadlibrary'),
    dict(file='Bin/stdshader_dx6.dll', sha256='36a12ed035fb9dbeb87b5c92fc11e6745afc49255cff995b8298f54a8d58fd33', base=0x37b0000, load='loadlibrary'),
    dict(file='Bin/stdshader_dx7.dll', sha256='8ec90e364b6f78afab7bfaa1867e9b5c55a8c3c6693ba5db96593a5b0ebed623', base=0x37f0000, load='loadlibrary'),
    dict(file='Bin/stdshader_dx8.dll', sha256='3a61bce24845c812efff7bb51819a40dff21356d11ec3e42d873fd3cebb554e5', base=0x3820000, load='loadlibrary'),
    dict(file='Bin/stdshader_dx9.dll', sha256='51f6d0b429e6a4a96b6dbf56c0563292cc24572a923b96ba2ab727195c7f93f3', base=0x3870000, load='loadlibrary'),
    dict(file='Bin/stdshader_dbg.dll', sha256='43acf09f3d77cb020a38a360c70da1640c3a2c863361f27dd6a1e8ceaa0cb360', base=0x38a0000, load='loadlibrary'),
    dict(file='Bin/vgui2.dll', sha256='5112b44654ba025c3fc96c3d9640f408f7a6549faa1ce5b4c708a2f8d0c89ee2', base=0x38e0000, load='loadlibrary'),
    dict(file='Bin/vguimatsurface.dll', sha256='2ac31c4c6485fa2e11d9f88321ff7d5befaf5988825f5d1751bb31ef6e73ab7c', base=0x3940000, load='loadlibrary'),
    dict(file='Bin/vphysics.dll', sha256='b8bbbf306b939055ce49548ace707cabc719783026d4044950b204de73d3ae10', base=0x39b0000, load='loadlibrary'),
    dict(file='Bin/vaudio_miles.dll', sha256='ea46f45ef4c3a7c54e45cea547acb42619fa7ad34ae278deb30ea5391892ff49', base=0x3ad0000, load='loadlibrary'),
    dict(file='Bin/voice_miles.dll', sha256='8ade90f0c7f8872bc03ac5eff62148e44a8a4819f7079ad0e777c0b8040c5655', base=0x3b00000, load='loadlibrary'),
    dict(file='Bin/vampire_python21.dll', sha256='2ce854ddd5191721f38ccbe6c19988655632c5c9a79fdfef03a4cd8f49b04645', base=None, load='loadlibrary'),
    dict(file='Bin/msvcrt.dll', sha256='d7cea69a98579d928e534070f5293e80ed7df38baf611b20717ef55aa1344a18', base=0x3b20000, load='loadlibrary'),
    dict(file='Vampire/cl_dlls/gameui.dll', sha256='5616e95e4906ec4757ae5b40b5e757b7c1fe133ba59d29ab4ee2554481855fe5', base=0x3b80000, load='loadlibrary'),
    dict(file='Vampire/cl_dlls/client.dll', sha256='e88beae0dd03af06493c71c5e8d87a6993b54e590cb6ad37cd3513c588582870', base=0x3c10000, load='loadlibrary'),
    dict(file='Vampire/dlls/vampire.dll', sha256='c546f4de2003624d72f54d03805e0dbe1d8157231adcc62368ff53fe6e48a76f', base=0x4310000, load='loadlibrary'),
]
# builds/ui_sites.py
MEM_OVERRIDES = {
    'ui_inv': ([0x3c5bc53, 0x3c5bcac, 0x3c5bd0d, 0x3c5bd55, 0x3c5c198, 0x3c5c1fc, 0x3c5cd99, 0x3c5cdfd, 0x3c5ce53, 0x3c5ceb7, 0x3c5d00c, 0x3c5d05f, 0x3c5d11e, 0x3c5d171, 0x3c5d1b4, 0x3c5d203, 0x3c5d259, 0x3c5d2bd, 0x3c5d629, 0x3c5d6aa, 0x3c5d6ce, 0x3c5d6f2, 0x3c5dae6, 0x3c5fb05, 0x3c5fb68, 0x3c5fd50, 0x3c5fd9d, 0x3c6001c, 0x3c6029d, 0x3c60366, 0x3c6038a, 0x3c603ae, 0x3c608e8, 0x3c60b1d, 0x3c60ede, 0x3c6111c, 0x3c61170, 0x3c614c5, 0x3c6154b, 0x3c617c8, 0x3c6180a, 0x3c618e8, 0x3c6192e, 0x3c61a22, 0x3c61a64, 0x3c61aa0, 0x3c62530, 0x3c62597, 0x3c62659, 0x3c626be, 0x3c627d1, 0x3c62819, 0x3c62ad7, 0x3c63166, 0x3c6382a, 0x3c6407c, 0x3c65731, 0x3c669da, 0x3c66a49, 0x3c66a9c, 0x3c6e1d7, 0x3c6e1fb, 0x3c6e26d, 0x3c6e2b7, 0x3c6e30d, 0x3c6e372, 0x3c6f1e4, 0x3c6f5b9, 0x3c6fb7a, 0x3c6fc17, 0x3c70132, 0x3c70308, 0x3c705f0, 0x3c7062e, 0x3c70810, 0x3c7084e, 0x3c70b4d, 0x3c70b8b, 0x3c70c07, 0x3c7192e, 0x3c7196c, 0x3c719ad, 0x3c71a41, 0x3c72621, 0x3c72de8, 0x3c72e26, 0x3c72ea8, 0x3c72eea, 0x3c72f3f, 0x3c72f7d, 0x3c72ffd, 0x3c7303b, 0x3c7306f, 0x3c731a2, 0x3c731e0, 0x3c738e1, 0x3c73a83, 0x3c73acb, 0x3c73bf9, 0x3c73c41, 0x3c740fc, 0x3c74396, 0x3c7472e, 0x3c747f3, 0x3c748ef, 0x3c7498f, 0x3c74a2f, 0x3c74c99, 0x3c74cc0, 0x3ce400e, 0x3d19bae, 0x3d75f08, 0x3d7b0e6, 0x3d7b1f7, 0x3d7b88b, 0x3d7b8c9, 0x3d7b9b5, 0x3d7b9f3, 0x3d7baf4, 0x3d7bb32, 0x3d7bc4b, 0x3d7bc89, 0x3d7bdaa, 0x3d7be4f, 0x3d7be6c, 0x3d7bf3f, 0x3d7bfa2, 0x3d7bfbf, 0x3d7c0d3, 0x3d7c199, 0x3d7c1b6, 0x3d7c1dd, 0x3d7c2cb, 0x3d7c370, 0x3d7c38d, 0x3d7c3b4, 0x3d7c3d1, 0x3d7c4a2, 0x3d7c505, 0x3d7c522, 0x3d7c549, 0x3d7c566, 0x3d7c684, 0x3d7c74a, 0x3d7c767, 0x3d7c78e, 0x3d7c7ab, 0x3d7c7d0, 0x3d7c8a3, 0x3d7c8e1, 0x3d7c8fe, 0x3d7c925, 0x3d7c942, 0x3d7c9fd, 0x3d7ca3b, 0x3d7ca58, 0x3d7cb15, 0x3d7cb53, 0x3d7cb70, 0x3d7cb97, 0x3d7cc84, 0x3d7ccc2, 0x3d7ccdf, 0x3d7cd06, 0x3d7cfdd, 0x3d7d0db, 0x3d7d74d, 0x3d7d76a, 0x3d7d905, 0x3d7d922, 0x3d7d98a, 0x3d7d9a7, 0x3d7da0e, 0x3d7da2b, 0x3d7da52, 0x3d7dc97, 0x3d7dcb4, 0x3d7e0e4, 0x3d7e101, 0x3d7e426, 0x3d7e443, 0x3d7e46a, 0x3d7e487, 0x3d7e4ec, 0x3d7e509, 0x3d7e530, 0x3d7e54d, 0x3d7e5af, 0x3d7e5cc, 0x3d7e5f3, 0x3d7e610, 0x3d7e635, 0x3d7e6ed, 0x3d7e70a, 0x3d7ee2b, 0x3d7ee5d, 0x3d81c10, 0x3d827a3, 0x3d827dd, 0x3d848e2, 0x3d84a09, 0x3d84bb9, 0x3d85416, 0x3d85a5c, 0x3d87fd1, 0x3d8800b, 0x3d8811c, 0x3d88158, 0x3d88223, 0x3d8825f, 0x3d88378, 0x3d883cc, 0x3d8847e, 0x3d884ce, 0x3d885b0, 0x3d885ec, 0x3d88931, 0x3d88bf6, 0x3d88c34, 0x3d88efb, 0x3d88f39, 0x3d89001, 0x3d8903f, 0x3d8b419, 0x3d8b7c5, 0x3d8b7ff, 0x3d90395, 0x3d927e4, 0x3d928a6, 0x3d928e4, 0x3d929e3, 0x3d92a21, 0x3d93455, 0x3d934a1, 0x3d935ec, 0x3d93638, 0x3d9390d, 0x3d9395c, 0x3d948a9, 0x3d94991, 0x3d94a11, 0x3d94a2e, 0x3d94ae3, 0x3d94b00, 0x3d94b44, 0x3d964d5, 0x3d965ba, 0x3d966c8, 0x3d96748, 0x3d96765, 0x3d968cb, 0x3d968ea, 0x3d9691a, 0x3d979eb, 0x3d97a3a, 0x3d9c05a, 0x3d9c094, 0x3d9c1eb, 0x3d9c225, 0x3db7f69, 0x3db7fca, 0x3db80a0, 0x3db80d3, 0x3db80fb, 0x3db813b, 0x3db81a1, 0x3db81e5, 0x3db8229, 0x3db9433, 0x3db94e4, 0x3db9594, 0x3db9653, 0x3dbb532, 0x3dbb5d4, 0x3dc35fb, 0x3dc6f1a, 0x3dc6fb4, 0x3dc88f1, 0x3dc893c, 0x3dc89a1, 0x3dc8aac, 0x3dc8b69, 0x3dc8bb2, 0x3dc8c05, 0x3dc8c58, 0x3dc8ca5, 0x3dc8ccc, 0x3dc8d1a, 0x3dc8d41, 0x3dc8d87, 0x3dcb75a, 0x3dcb9d8, 0x3dd3311, 0x3dd3d20, 0x3dd3d98, 0x3dd3ed6, 0x3dd42b0, 0x3dd4360, 0x3dd4386, 0x3dd442a, 0x3dd4488, 0x3dd7a53, 0x3dd8462, 0x3dda703, 0x3dda760, 0x3dda7d1, 0x3ddae60, 0x3ddaead], 0x3e37ec8),
    'ui_width': ([0x3c6f1ea, 0x3c6f5bf, 0x3d7c3ba, 0x3d7c54f, 0x3d7c794, 0x3d7c92b, 0x3d7e470, 0x3d7e536, 0x3d7e5f9, 0x3d7ee31, 0x3d7ee63, 0x3d848e8, 0x3d84a0f, 0x3d84bbf, 0x3d979d2, 0x3d979f1, 0x3d97a40], 0x3e3a380),
    'ui_invf': ([0x3c77480], 0x3e3b97c),
    'ui_scalef': ([0x3d01c00], 0x3e3554c),
    'ui_mid254': ([0x3d7b8cf], 0x3e5abc0),
    'ui_mid301': ([0x3d7b9f9], 0x3e5a900),
    'ui_mid444': ([0x3d7bb38], 0x3e5a8f0),
    'ui_mid587': ([0x3d7bc8f], 0x3e5a8e8),
}
CONSTS = {'ui_text0': dict(value=0x3e958e0, insns=[0x3c62322]), 'ui_text1': dict(value=0x3e958fc, insns=[0x3c623c2])}
# builds/sites.py
SITE_HOOKS = {
    0x463c400: ('corpse_no_fade', [0x463c429]),
    0x4575d72: ('corpse_fade_rats', []),
    0x463ba84: ('npc_drop_all', []),
    0x4464e93: ('ragdoll_debris', []),
    0x463d142: ('stack_drop_one', [0x463d16f]),
    0x448788c: ('stack_switch', []),
    0x448724e: ('stack_pickup', []),
    0x43e2dc1: ('fov_set', []),
    0x4549e01: ('fov_zoom_out', []),
    0x3c50998: ('no_tracers', [0x3c50a4f]),
    0x43e6dd8: ('history_set', []),
    0x43e6deb: ('history_clear', []),
    0x4516ad1: ('history_same', [0x4516ad9, 0x4516bcf]),
    0x447c558: ('warform_flag', []),
    0x464e9be: ('frenzy_keep', [0x464e9d4]),
    0x4509177: ('warform_shadow', [0x4508fa3]),
    0x46610d7: ('warform_same', [0x46610df, 0x4661131]),
    0x44f56e0: ('warform_target', []),
    0x44f5b30: ('warform_target', []),
    0x464ed73: ('warform_skip', [0x464ed9e]),
    0x3dada7d: ('filter_load', [0x3dada81, 0x3dadacd]),
    0x447c5be: ('wolf_watch', []),
    0x457ad63: ('wolf_trace', []),
    0x457eb35: ('wolf_trace', []),
    0x45b9aeb: ('wolf_trace', []),
    0x45f362c: ('wolf_trace', []),
    0x45f38a3: ('wolf_trace', []),
    0x46dbb55: ('wolf_trace', []),
    0x46dbc4e: ('wolf_trace', []),
    0x46dbd2f: ('wolf_trace', []),
    0x457e840: ('wolf_ground', []),
    0x2007a440: ('proj_aspect', [0x2007a452]),
    0x200fc8a7: ('any_mode', [0x200fc8cb]),
    0x200fc8f8: ('own_modes', []),
    0x3d9b8cd: ('figure_width', []),
    0x3d9b8eb: ('figure_place', []),
    0x3da1fcd: ('hor_plus', [0x3da1fe3]),
}
