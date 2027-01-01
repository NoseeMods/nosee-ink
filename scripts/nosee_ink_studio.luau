-- Nosee Ink 0.3.10.4, the studios: two shops of the city whose doors are closed in the game become tattoo studios with furniture,
-- light, an artist, customers, signs and a mark on the map. Written in the subset shared by Luau and plain Lua, so it can
-- be tested outside the game. The rooms, signs and floors are models made by the setup from the player's own game files.

-- Middle of the front on the floor (x, y, z at 4 to 6), then the doors of the game that go: model, x, y, z
local SHUT = {
    { "Suburbs", nil, nil, -1220.1, 683.8, 3.3,
        { { "prop_am_door_com_06d_l", -1219.4, 684.4, 3.3 }, { "prop_am_door_com_06d_r", -1220.9, 683.2, 3.3 } } },
    { "South Beach", nil, nil, 1981.1, -150.6, 1.8,
        { { "prop_am_door_com_01a_l", 1983.518, -150.622, 1.772 } } }, -- a fixed one: ours hangs in its place, see DOORS
}
-- Direction from the door into the shop, same order as SHUT.
local INWARD = { { 0.645, -0.764 }, { 0, -1 } }
local hidden = {} -- { model hash, x, y, z }
local opened = false -- the doors are taken away once, when the player is in the world
-- Lamps, after the light tables of the game's own tattoo shops (metadata "lodlights"):
-- two rows of near white ceiling panels (power 1000-5000, range 4-6 m) and cool work lamps low over the chairs.
-- Places and power from there; the colours are a cold white throughout.
-- metres into the shop, metres to the side, metres above the floor, power, range, red, green, blue
local LAMPS = {
    { 1.3, -1.25, 2.75, 2000, 6, 206, 226, 255 }, { 1.3, 1.25, 2.75, 2000, 6, 214, 232, 255 },
    { 3.6, -1.25, 2.75, 2000, 6, 206, 226, 255 }, { 3.6, 1.25, 2.75, 2000, 6, 206, 226, 255 },
    { 5.9, -1.25, 2.75, 2000, 6, 214, 232, 255 }, { 5.9, 1.25, 2.75, 2000, 6, 206, 226, 255 },
    { 2.9, 1.6, 1.6, 700, 3, 200, 222, 255 }, { 5.2, -1.6, 1.6, 700, 3, 200, 222, 255 },
}
-- Coloured lights along the walls: metres into the shop, metres to the side, height, place in the colour circle
local GLOW = {
    { 0.8, -2.2, 2.3, 0 }, { 0.8, 2.2, 2.3, 0.5 }, { 3.2, -2.2, 2.3, 0.17 }, { 3.2, 2.2, 2.3, 0.67 },
    { 6.2, -2.2, 2.3, 0.33 }, { 6.2, 2.2, 2.3, 0.83 },
}
local GLOW_POWER = 1500
local glow = { time = 0 }
-- Where the shop model stands exactly: x, y, floor, heading in degrees (its +y goes into the shop).
local ANCHOR = { { -1220.1049, 683.7845, 3.3016, 220.177 }, { 1981.1, -150.59, 1.83, 180 } }
-- The furniture: our own plan for this room, with pieces of the game's two finest tattoo shops (nm04, dn25).
-- model, metres to the right, metres into the shop, metres above the floor, heading in degrees, lowest point of the
-- model below its origin (the game sets a new object down on its lowest point, not on its origin), colour number
-- The computer is the one-piece far model: the screen of the full one keeps its old heading when the object is turned.
local DECOR = {
    { "mint_mirror_wall_l_13a", 1.82, 7.05, 1.32, -180, -1.239 },
    { "mint_mdnhc_counter_wood_ecl_01b", -1.35, 1.6, 0, 90, 0 },
    { "prop_am_shelves_wood_mod_01a", 0.42, 7.11, 0, 0, 0 },
    { "mint_mirror_wall_m_10a", 2.51, 4.45, 1.75, 90, -0.449 },
    { "mint_mirror_wall_m_10a", -2.46, 4.45, 1.75, -90, -0.449 },
    { "prop_am_sofa_07a_2s", 2.12, 2.6, 0, -90, 0, 5 },
    { "prop_am_chair_tattoo_02a", -1.1, 4.35, 0, 18, 0.003, 1 },
    { "prop_am_tool_trolley_01a", 2.52, 4.45, 0, -90, 0, 5 },
    { "prop_am_tool_trolley_01a", -2.47, 4.45, 0, 90, 0, 5 },
    { "prop_am_chair_office_08a", -1.2, 6.1, 0, -90, 0, 7 },
    { "prop_am_chair_stool_08a", 0.1, 5.1, 0, 30, 0, 1 },
    { "prop_am_chair_stool_08a", -1.75, 3.2, 0, -30, 0, 1 },
    { "prop_am_light_pendant_mtl_01b", -1.05, 1, 6.26, 0, -4.214 },
    { "prop_am_light_pendant_mtl_01b", -1.05, 2.2, 6.26, 0, -4.214 },
    { "prop_am_light_track_01", 1.2, 4.4, 3.2, 90, -0.634, 1 },
    { "prop_am_light_track_01", -1.2, 4.4, 3.2, 90, -0.634, 1 },
    { "prop_am_light_track_01", 0.55, 1.75, 3.2, 90, -0.634, 1 },
    { "mint_rug_14a", 0.75, 1.45, 0.004, 90, 0 },
    { "mint_mat_entrance_05a", 0.45, 4.35, 0.007, 0, 0 }, -- under the feet at SPOT: the pose stands a little behind it
    { "prop_am_light_floor_task_02a", -1.25, 5.6, 0, -18, 0 },
    { "veg_pot_snakeplant_int_01", 2.12, 0.75, 0, 40, 0 },
    { "prop_am_table_drawing_01a", -2.05, 6.15, 0, 90, 0 },
    { "prop_am_light_floor_club_shade_06a", -2.2, 0.35, 0, 0, 0 },
    { "veg_pot_snakeplant_int_02", 2.12, 5.75, 0, -74, 0 },
    { "prop_am_cart_medical_02a", -0.55, 6.82, 0, 0, 0 },
    { "mint_art_wall_tat_01a", -2.47, 1.6, 1.75, 90, -0.444 },
    { "prop_am_arm_rest_01b", -0.38, 3.85, 0, 90, 0 },
    { "prop_am_books_cars_01a", 0.47, 6.86, 1.275, 0, 0 },
    { "veg_pot_croton_int_02", -0.93, 0.7, 0.898, 28, 0 },
    { "prop_am_light_table_task_swing_03a", 2.14, 4.01, 1.059, -83, 0 },
    { "prop_am_pc_01a_batchlod", -0.95, 1.35, 0.898, -103, -0.001 },
    { "mint_art_wall_tat_02e", 2.52, 3.3, 1.75, -90, -0.301 },
    { "mint_art_wall_tat_02a", 2.52, 2.1, 1.75, -90, -0.301 },
    { "mint_art_wall_tat_02b", -2.47, 5.75, 2.1, 90, -0.301 },
    { "mint_art_wall_tat_02c", -2.47, 6.45, 2.1, 90, -0.301 },
    { "mint_art_wall_tat_02f", -0.55, 7.11, 1.75, 0, -0.3 },
    { "mint_art_wall_tat_02d", 2.52, 2.7, 1.75, -90, -0.3 },
    { "prop_am_notebook_03a", -0.99, 1.41, 0.594, -90, -0.003 },
    { "prop_am_tattoo_ink_03a", 2.4, 4.23, 1.07, -89, 0 },
    { "prop_am_bin_int_04a", -2.28, 2.95, 0, 90, 0 },
    { "prop_am_clock_wall_01a", -1.2, 7.11, 1.9, 0, -0.07 },
    { "prop_am_bird_taxidermy_06a", 0.03, 6.85, 1.975, 0, -0.004 },
    { "prop_am_tattoo_clutter_01c", -2.15, 4.61, 1.07, 90, 0 },
    { "prop_am_needle_bin_01a", 2.25, 3.68, 0, 0, 0 },
    { "prop_am_magazine_pile_01a", 0.11, 6.85, 0.574, -95, 0 },
    { "prop_am_magazine_pile_01a", 0.72, 6.87, 0.574, 80, 0 },
    { "prop_am_plastic_wrap_01a", -2.42, 4.08, 1.07, 86, 0 },
    { "prop_am_sketch_pad_01a", -1.01, 0.92, 0.594, -2, 0 },
    { "prop_am_light_track_01_head", 1.2, 3.1, 2.57, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 1.2, 4, 2.57, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", 1.2, 4.9, 2.57, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 1.2, 5.8, 2.57, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", -1.2, 3.1, 2.57, -180, -0.322, 3 },
    { "prop_am_light_track_01_head", -1.2, 4, 2.57, -90, -0.322, 3 },
    { "prop_am_light_track_01_head", -1.2, 4.9, 2.57, -180, -0.322, 3 },
    { "prop_am_light_track_01_head", -1.2, 5.8, 2.57, -90, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.55, 0.7, 2.57, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.55, 1.8, 2.57, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.55, 2.9, 2.57, -180, -0.322, 3 },
    { "prop_am_orn_spiritual_02a", 0.01, 6.86, 0.923, 12, 0 },
    { "prop_am_tablet_02a", -0.86, 2.28, 0.9, 90, 0 },
    { "prop_am_tattoo_spraybottle_01a", -2.16, 4.87, 1.071, 86, 0 },
    { "prop_am_tablet_01a", -0.99, 2.09, 0.594, -85, 0 },
    { "prop_am_kitchen_roll_02a", -2.28, 4.85, 1.07, 86, 0 },
    { "prop_am_desktop_holder_03a", -1.2, 0.7, 0.9, -176, 0 },
    { "gmt_acc_display_grillz_tray_01a", -0.49, 6.65, 0.953, -43, 0, 1 },
    { "gmt_acc_display_grillz_tray_01a", -0.68, 6.92, 0.953, 0, 0, 1 },
    { "prop_am_tissue_box_01a", -2.28, 5.01, 1.07, -179, 0 },
    { "prop_am_tattoo_needles_01b", -2.08, 4.72, 1.07, -24, 0 },
    { "prop_am_orn_spiritual_01a", 0.82, 6.86, 0.917, -15, 0 },
    { "prop_am_lotion_body_pharaoh_01a", 2.33, 4.99, 1.07, 160, 0 },
    { "prop_am_camera_digital_01a", -0.88, 1.7, 0.654, 128, -0.06 },
    { "prop_am_tattoo_ink_02a", -2.29, 3.98, 1.071, 46, 0 },
    { "gmt_acc_display_grillz_stand_01a", 2.17, 4.15, 1.07, -126, 0 },
    { "prop_am_tattoo_spraybottle_02a", 2.22, 4.83, 1.07, -89, 0 },
    { "prop_am_tattoo_spraybottle_02a", -2.25, 4.75, 1.071, 55, 0 },
    { "prop_am_chip_n_pin_01a", -0.92, 2.5, 0.9, 100, 0 },
    { "prop_am_receipt_printer_01a", -1.01, 2, 0.9, -90, 0 },
    { "prop_am_orn_pyramid_01a", 0.07, 6.86, 1.619, 0, 0 },
    { "prop_am_jar_food_02a", -2.08, 5, 1.069, -80, 0 },
    { "veg_pot_succulent_int_05", -0.83, 0.83, 0.899, 25, 0 },
    { "prop_am_camera_digital_02a", -1.06, 1.89, 0.64, 50, -0.047 },
    { "prop_am_pencil_01a", -2.08, 3.98, 1.071, -139, 0 },
    { "prop_am_tattoo_ink_01a", 2.42, 4.76, 1.07, -89, 0 },
    { "prop_am_tattoo_ink_01a", 2.42, 4.9, 1.07, -178, 0 },
    { "prop_am_tattoo_ink_01a", -2.31, 4.29, 1.071, 55, 0 },
    { "prop_am_tattoo_ink_01a", -2.31, 4.14, 1.071, 124, 0 },
    { "prop_am_orn_modern_04b", 0.41, 6.85, 1.975, 0, 0 },
    { "prop_am_pc_mouse_01a", -1.22, 1.04, 0.9, -110, 0 },
    { "prop_am_jelly_tub_01a", 2.12, 4.9, 1.07, -78, 0 },
    { "prop_am_jelly_tub_01a", -2.24, 3.9, 1.071, 30, 0 },
    { "prop_am_spray_medical_01a", 2.12, 4.81, 1.07, 98, 0 },
    { "prop_am_toiletroll_01a", 2.41, 4.56, 1.07, 160, 0 },
    { "veg_pot_succulent_int_01", -0.78, 0.67, 0.898, 25, 0 },
    { "prop_am_tattoo_machine_01a", 2.13, 4.5, 1.067, 86, 0 },
    { "prop_am_tattoo_machine_01a", 2.22, 4.67, 1.067, 160, 0 },
    { "prop_am_tattoo_machine_01a", 0.78, 6.85, 1.621, 38, 0 },
    { "prop_am_tattoo_machine_01a", 0.29, 6.83, 0.921, 30, 0 },
    { "prop_am_tattoo_machine_01a", 0.57, 6.83, 0.921, 38, 0 },
    { "prop_am_tattoo_machine_01a", 0.56, 6.86, 1.621, 40, 0 },
    { "prop_am_tattoo_machine_01a", 0.34, 6.85, 1.621, 40, 0 },
    { "veg_pot_aspidistra_int_01", 0.75, 6.85, 1.975, 0, 0 },
    { "prop_am_sign_neon_open_02a", 1.72, 0.2, 2.75, 0, -1.124 },
    { "mint_display_pawn_guitar_01a", 2.25, 1.2, 2.94, -90, -0.766 },
    { "mint_skateboards_dsp_03a", 2.54, 1.2, 1.6, -90, -0.446 },
    { "prop_am_door_com_06a_l", -0.94, 0, 0, 0, 0 }, -- the two doors slide, see DOORS
    { "prop_am_door_com_06a_r", 0.98, 0, 0, 0, 0 },
    { "prop_am_radio_01a", -0.72, 1.12, 0.898, 90, 0 }, -- plays by itself; the game offers its own radio wheel on it
    { "prop_am_speaker_01a", 2.14, 6.72, 0, -40, 0 },
    { "prop_am_stereo_01a", 2.14, 6.72, 0.796, -40, 0 }, -- the second radio, for the back of the shop
    { "prop_am_jukebox_03a", -2.47, 3.15, 0.35, 90, 0.76 },
    { "prop_am_light_table_liquid_lamp_01a", -0.79, 1.86, 0.898, 0, 0 },
    { "prop_am_light_table_liquid_lamp_01a", 0.95, 6.9, 1.975, 0, 0 },
}
-- The second studio, 10 x 8.6 m: the counter on the left, seats on the right, two places to work at the back.
local DECOR_BIG = {
    { "prop_am_door_com_01a_r", -2.418, 0.032, -0.058, 180, 0 }, -- turns on its hinge, see DOORS. The game's own is the "_l": ours must be another model, see watch_shut
    { "mint_mdnhc_counter_wood_ecl_01b", -3.818, 2.5, 0, 90, 0 },
    { "mint_art_wall_tat_01a", -4.938, 2.5, 1.75, 90, -0.444 },
    { "veg_pot_croton_int_02", -3.398, 1.6, 0.898, 28, 0 },
    { "prop_am_pc_01a_batchlod", -3.418, 2.25, 0.898, -103, -0.001 },
    { "prop_am_notebook_03a", -3.458, 2.31, 0.594, -90, -0.003 },
    { "prop_am_sketch_pad_01a", -3.478, 1.82, 0.594, -2, 0 },
    { "prop_am_tablet_02a", -3.328, 3.18, 0.9, 90, 0 },
    { "prop_am_tablet_01a", -3.458, 2.99, 0.594, -85, 0 },
    { "prop_am_desktop_holder_03a", -3.668, 1.6, 0.9, -176, 0 },
    { "prop_am_camera_digital_01a", -3.348, 2.6, 0.654, 128, -0.06 },
    { "prop_am_chip_n_pin_01a", -3.388, 3.4, 0.9, 100, 0 },
    { "prop_am_receipt_printer_01a", -3.478, 2.9, 0.9, -90, 0 },
    { "veg_pot_succulent_int_05", -3.298, 1.73, 0.899, 25, 0 },
    { "prop_am_camera_digital_02a", -3.528, 2.79, 0.64, 50, -0.047 },
    { "prop_am_pc_mouse_01a", -3.688, 1.94, 0.9, -110, 0 },
    { "veg_pot_succulent_int_01", -3.248, 1.57, 0.898, 25, 0 },
    { "prop_am_radio_01a", -3.188, 2.02, 0.898, 90, 0 },
    { "prop_am_light_table_liquid_lamp_01a", -3.258, 2.76, 0.898, 0, 0 },
    { "prop_am_light_pendant_mtl_01b", -3.518, 1.9, 6.51, 0, -4.214 },
    { "prop_am_light_pendant_mtl_01b", -3.518, 3.1, 6.51, 0, -4.214 },
    { "mint_mirror_wall_m_10a", -4.928, 5.85, 1.75, -90, -0.449 },
    { "prop_am_chair_tattoo_02a", -3.568, 5.75, 0, 18, 0.003, 1 },
    { "prop_am_tool_trolley_01a", -4.938, 5.85, 0, 90, 0, 5 },
    { "prop_am_chair_stool_08a", -2.368, 6.5, 0, 30, 0, 1 },
    { "prop_am_chair_stool_08a", -4.218, 4.6, 0, -30, 0, 1 },
    { "prop_am_light_floor_task_02a", -3.718, 7, 0, -18, 0 },
    { "prop_am_arm_rest_01b", -2.848, 5.25, 0, 90, 0 },
    { "prop_am_bin_int_04a", -4.748, 4.35, 0, 90, 0 },
    { "prop_am_tattoo_clutter_01c", -4.618, 6.01, 1.07, 90, 0 },
    { "prop_am_plastic_wrap_01a", -4.888, 5.48, 1.07, 86, 0 },
    { "prop_am_tattoo_spraybottle_01a", -4.628, 6.27, 1.071, 86, 0 },
    { "prop_am_kitchen_roll_02a", -4.748, 6.25, 1.07, 86, 0 },
    { "prop_am_tissue_box_01a", -4.748, 6.41, 1.07, -179, 0 },
    { "prop_am_tattoo_needles_01b", -4.548, 6.12, 1.07, -24, 0 },
    { "prop_am_tattoo_ink_02a", -4.758, 5.38, 1.071, 46, 0 },
    { "prop_am_tattoo_spraybottle_02a", -4.718, 6.15, 1.071, 55, 0 },
    { "prop_am_jar_food_02a", -4.548, 6.4, 1.069, -80, 0 },
    { "prop_am_pencil_01a", -4.548, 5.38, 1.071, -139, 0 },
    { "prop_am_tattoo_ink_01a", -4.778, 5.69, 1.071, 55, 0 },
    { "prop_am_tattoo_ink_01a", -4.778, 5.54, 1.071, 124, 0 },
    { "prop_am_jelly_tub_01a", -4.708, 5.3, 1.071, 30, 0 },
    { "mint_mirror_wall_m_10a", 5.016, 5.85, 1.75, 90, -0.449 },
    { "prop_am_tool_trolley_01a", 5.026, 5.85, 0, -90, 0, 5 },
    { "prop_am_light_table_task_swing_03a", 4.646, 5.41, 1.059, -83, 0 },
    { "prop_am_tattoo_ink_03a", 4.906, 5.63, 1.07, -89, 0 },
    { "prop_am_needle_bin_01a", 4.756, 5.08, 0, 0, 0 },
    { "prop_am_lotion_body_pharaoh_01a", 4.836, 6.39, 1.07, 160, 0 },
    { "gmt_acc_display_grillz_stand_01a", 4.676, 5.55, 1.07, -126, 0 },
    { "prop_am_tattoo_spraybottle_02a", 4.726, 6.23, 1.07, -89, 0 },
    { "prop_am_tattoo_ink_01a", 4.926, 6.16, 1.07, -89, 0 },
    { "prop_am_tattoo_ink_01a", 4.926, 6.3, 1.07, -178, 0 },
    { "prop_am_jelly_tub_01a", 4.626, 6.3, 1.07, -78, 0 },
    { "prop_am_spray_medical_01a", 4.626, 6.21, 1.07, 98, 0 },
    { "prop_am_toiletroll_01a", 4.916, 5.96, 1.07, 160, 0 },
    { "prop_am_tattoo_machine_01a", 4.636, 5.9, 1.067, 86, 0 },
    { "prop_am_tattoo_machine_01a", 4.726, 6.07, 1.067, 160, 0 },
    { "prop_am_chair_tattoo_02a", 3.6, 5.75, 0, -18, 0.003, 1 },
    { "prop_am_arm_rest_01b", 2.88, 5.25, 0, -90, 0 },
    { "prop_am_light_floor_task_02a", 3.75, 7, 0, 18, 0 },
    { "prop_am_chair_stool_08a", 2.35, 6.45, 0, -30, 0, 1 },
    { "prop_am_light_track_01", 3.706, 5.8, 3.45, 90, -0.634, 1 },
    { "prop_am_light_track_01", -3.668, 5.8, 3.45, 90, -0.634, 1 },
    { "prop_am_light_track_01", 0.6, 2.1, 3.45, 90, -0.634, 1 },
    { "prop_am_light_track_01_head", 3.706, 4.5, 2.82, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 3.706, 5.4, 2.82, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", 3.706, 6.3, 2.82, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 3.706, 7.2, 2.82, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", -3.668, 4.5, 2.82, -180, -0.322, 3 },
    { "prop_am_light_track_01_head", -3.668, 5.4, 2.82, -90, -0.322, 3 },
    { "prop_am_light_track_01_head", -3.668, 6.3, 2.82, -180, -0.322, 3 },
    { "prop_am_light_track_01_head", -3.668, 7.2, 2.82, -90, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.6, 1.05, 2.82, 0, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.6, 2.15, 2.82, 90, -0.322, 3 },
    { "prop_am_light_track_01_head", 0.6, 3.25, 2.82, -180, -0.322, 3 },
    { "mint_mirror_wall_l_13a", 2.42, 8.54, 1.32, -180, -1.239 },
    { "prop_am_shelves_wood_mod_01a", -0.64, 8.6, 0, 0, 0 },
    { "prop_am_shelves_wood_mod_01a", 0.64, 8.6, 0, 0, 0 },
    { "prop_am_chair_office_08a", -3.668, 7.59, 0, -90, 0, 7 },
    { "mint_rug_14a", 2.9, 2.4, 0.004, 90, 0 },
    { "mint_mat_entrance_05a", 0, 5.55, 0.007, 0, 0 }, -- where the player stands for the tattoo
    { "veg_pot_snakeplant_int_01", 4.626, 0.63, 0, 40, 0 },
    { "prop_am_table_drawing_01a", -4.518, 7.64, 0, 90, 0 },
    { "prop_am_light_floor_club_shade_06a", -4.668, 0.55, 0, 0, 0 },
    { "veg_pot_snakeplant_int_02", 4.626, 7.35, 0, -74, 0 },
    { "prop_am_cart_medical_02a", -2.05, 8.31, 0, 0, 0 },
    { "prop_am_books_cars_01a", -0.59, 8.35, 1.275, 0, 0 },
    { "prop_am_books_cars_01a", 0.59, 8.35, 1.275, 0, 0 },
    { "mint_art_wall_tat_02e", 5.026, 3.55, 1.75, -90, -0.301 },
    { "mint_art_wall_tat_02a", 5.026, 2.35, 1.75, -90, -0.301 },
    { "mint_art_wall_tat_02b", -4.938, 7.24, 2.1, 90, -0.301 },
    { "mint_art_wall_tat_02c", -4.938, 7.94, 2.1, 90, -0.301 },
    { "mint_art_wall_tat_02f", -2.05, 8.6, 1.75, 0, -0.3 },
    { "mint_art_wall_tat_02d", 5.026, 2.95, 1.75, -90, -0.3 },
    { "prop_am_clock_wall_01a", -2.95, 8.6, 1.9, 0, -0.07 },
    { "prop_am_bird_taxidermy_06a", -1.03, 8.34, 1.975, 0, -0.004 },
    { "prop_am_magazine_pile_01a", -0.95, 8.34, 0.574, -95, 0 },
    { "prop_am_magazine_pile_01a", -0.34, 8.36, 0.574, 80, 0 },
    { "prop_am_orn_spiritual_02a", -1.05, 8.35, 0.923, 12, 0 },
    { "gmt_acc_display_grillz_tray_01a", -1.99, 8.14, 0.953, -43, 0, 1 },
    { "gmt_acc_display_grillz_tray_01a", -2.18, 8.41, 0.953, 0, 0, 1 },
    { "prop_am_orn_spiritual_01a", -0.24, 8.35, 0.917, -15, 0 },
    { "prop_am_orn_pyramid_01a", -0.99, 8.35, 1.619, 0, 0 },
    { "prop_am_orn_pyramid_01a", 0.99, 8.35, 1.619, 0, 0 },
    { "prop_am_orn_modern_04b", -0.65, 8.34, 1.975, 0, 0 },
    { "prop_am_orn_modern_04b", 0.65, 8.34, 1.975, 0, 0 },
    { "prop_am_tattoo_machine_01a", -0.28, 8.34, 1.621, 38, 0 },
    { "prop_am_tattoo_machine_01a", 0.28, 8.34, 1.621, 38, 0 },
    { "prop_am_tattoo_machine_01a", -0.77, 8.32, 0.921, 30, 0 },
    { "prop_am_tattoo_machine_01a", 0.77, 8.32, 0.921, 30, 0 },
    { "prop_am_tattoo_machine_01a", -0.49, 8.32, 0.921, 38, 0 },
    { "prop_am_tattoo_machine_01a", 0.49, 8.32, 0.921, 38, 0 },
    { "prop_am_tattoo_machine_01a", -0.5, 8.35, 1.621, 40, 0 },
    { "prop_am_tattoo_machine_01a", 0.5, 8.35, 1.621, 40, 0 },
    { "prop_am_tattoo_machine_01a", -0.72, 8.34, 1.621, 40, 0 },
    { "prop_am_tattoo_machine_01a", 0.72, 8.34, 1.621, 40, 0 },
    { "veg_pot_aspidistra_int_01", -0.31, 8.34, 1.975, 0, 0 },
    { "veg_pot_aspidistra_int_01", 0.31, 8.34, 1.975, 0, 0 },
    { "prop_am_sign_neon_open_02a", 1.9, 0.2, 3, 0, -1.124 },
    { "mint_display_pawn_guitar_01a", 4.756, 1.4, 2.94, -90, -0.766 },
    { "mint_skateboards_dsp_03a", 5.046, 1.4, 1.6, -90, -0.446 },
    { "prop_am_speaker_01a", 4.646, 8.2, 0, -40, 0 },
    { "prop_am_stereo_01a", 4.646, 8.2, 0.796, -40, 0 },
    { "prop_am_jukebox_03a", -4.938, 4.4, 0.35, 90, 0.76 },
    { "prop_am_light_table_liquid_lamp_01a", -0.11, 8.39, 1.975, 0, 0 },
    { "prop_am_sofa_07a_3s", 4.62, 2.45, 0, -90, 0, 5 },
    { "prop_am_sofa_07a_1s", 3.3, 0.64, 0, 180, 0, 5 },
    { "mint_art_wall_tat_01a", 3.3, 0.078, 1.75, 180, -0.444 },
}
-- The people: the game's own tattoo artist and its customers. model, right, into the shop, heading, what they do (scenario).
-- Sitting down is not possible here: the game takes the order, but the person stays on their feet.
local PEOPLE = {
    { "s_m_x_dt_tattooparlour_casual_mixed_low_00", -1.75, 1.6, -90, 0x42F05C9B }, -- shopkeeper behind the counter
    { "s_f_x_dt_tattoopatron_00", 1.25, 2.25, 90, 0xA98783F1, 2 }, -- sits on the sofa; the last number: the place in PLACES_IN
    { "s_m_x_dt_tattoopatron_00", 0.1, 3.0, 90, 0x240964F6, 3 }, -- the other seat; starts apart, so that nobody is mistaken for the other
}
-- Where customers spend their time in the shop: right, into the shop, heading, what they do there.
local PLACES_IN = {
    { -0.1, 2.3, 90, { 0x240964F6, 0xC6315488, 0x219B88D6 } }, -- at the counter: arms crossed, wait, stand
    -- In front of the sofa. seat: right, into the shop, height, and what they do there (sofa left/right side and middle:
    -- plain, bored). The other list is for when sitting fails.
    { 1.25, 2.25, 90, { 0xA98783F1, 0xC6315488 }, seat = { 1.95, 2.25, 0.45, { 0x6E4D81EE, 0x29CA37CC, 0xDCB81ADD } } },
    { 1.25, 2.95, 90, { 0xA98783F1, 0xC6315488 }, seat = { 1.95, 2.95, 0.45, { 0xE401DEB2, 0x3934354A, 0xDCB81ADD } } },
}
-- What the artist does behind the counter: shopkeeper, the same without the counter. Nothing with a thing in the hand:
-- when that ends the thing is dropped, and the floor was full of tablets.
local WORKING = { 0x42F05C9B, 0x2380A8BF }
local SMOKE = { -1.9, -1.3, 180, { 0x53C5566F } } -- beside the door, facing the street
local FRONT, INSIDE = { 0.3, -1.4 }, { 0.35, 0.9 } -- everybody passes the door in a straight line between these two
local STREET = { { -9, -2.6 }, { 9, -2.6 }, { -15, -2.6 }, { 15, -2.6 }, { -22, -2.6 }, { 22, -2.6 } } -- customers come from here, out of sight
local LOOKS = {
    "s_f_x_ab_tattoopatron_00", "s_f_x_ct_tattoopatron_00", "s_f_x_dt_tattoopatron_00",
    "s_f_x_ha_tattoopatron_00", "s_f_x_kl_tattoopatron_00", "s_f_x_lc_tattoopatron_00",
    "s_f_x_ob_tattoopatron_00", "s_f_x_pg_tattoopatron_00", "s_f_x_rr_tattoopatron_00",
    "s_m_x_ab_tattoopatron_00", "s_m_x_ct_tattoopatron_00", "s_m_x_dt_tattoopatron_00",
    "s_m_x_ha_tattoopatron_00", "s_m_x_kl_tattoopatron_00", "s_m_x_lc_tattoopatron_00",
    "s_m_x_ob_tattoopatron_00", "s_m_x_pg_tattoopatron_00", "s_m_x_rr_tattoopatron_00",
}
local SPOT = { 0.45, 4.1, 0 } -- the pose turns the body round: with 0 the face looks out to the street -- where the player stands for the tattoo, facing the door
-- White light on that spot from all sides. metres from the spot into the shop, to the right, height
local WORK = { { -1.5, -1.1, 2.1 }, { -1.5, 1.1, 2.1 }, { 1.4, -1.1, 2.2 }, { 1.4, 1.1, 2.2 }, { -1.5, 0, 1.1 }, { 0, 0, 2.7 } }
local WORK_POWER = 700
-- While tattooing: a ring of light around the player, and a key light that goes with the camera, always as far from
-- the body, so that the skin is as bright by day and night, from every side and in close-ups. Strong enough against
-- the sunny street behind the windows. The coloured lights are off then: a design is seen in its own colours.
-- What else differs with the room: how far it goes to the sides and back, where the door is and how wide, where
-- somebody can walk inside (left, right before the first 1.5 metres, right behind them, back), how far an open door stands back.
local ROOM = { side = 2.6, deep = 7.2, door = 0, half = 0.7, walk = { -0.55, 1.6, 1.25, 3.4 }, back = 0.09 }
local PLAN = {
    { LAMPS, GLOW, DECOR, PEOPLE, PLACES_IN, SMOKE, FRONT, INSIDE, SPOT, ROOM },
    {
        {
            { 1.5, -3.3, 2.95, 2400, 6.5, 206, 226, 255 }, { 1.5, 0, 2.95, 2400, 6.5, 214, 232, 255 }, { 1.5, 3.3, 2.95, 2400, 6.5, 206, 226, 255 },
            { 4.4, -3.3, 2.95, 2400, 6.5, 206, 226, 255 }, { 4.4, 0, 2.95, 2400, 6.5, 206, 226, 255 }, { 4.4, 3.3, 2.95, 2400, 6.5, 214, 232, 255 },
            { 7.2, -3.3, 2.95, 2400, 6.5, 214, 232, 255 }, { 7.2, 0, 2.95, 2400, 6.5, 206, 226, 255 }, { 7.2, 3.3, 2.95, 2400, 6.5, 206, 226, 255 },
            { 5.7, -3.9, 1.6, 700, 3, 200, 222, 255 }, { 5.7, 3.9, 1.6, 700, 3, 200, 222, 255 },
        },
        {
            { 0.9, -4.6, 2.4, 0 }, { 0.9, 4.6, 2.4, 0.5 }, { 3.4, -4.6, 2.4, 0.12 }, { 3.4, 4.6, 2.4, 0.62 },
            { 6, -4.6, 2.4, 0.25 }, { 6, 4.6, 2.4, 0.75 }, { 8.2, -2.6, 2.4, 0.37 }, { 8.2, 1.8, 2.4, 0.87 },
        },
        DECOR_BIG,
        {
            { PEOPLE[1][1], -4.22, 2.5, -90, 0x42F05C9B },
            { PEOPLE[2][1], 3.75, 1.75, 90, 0xA98783F1, 2 },
            { PEOPLE[3][1], 3.0, 3.15, 90, 0x240964F6, 4 }, -- within 2 metres of the own seat, see staff
        },
        {
            { -2.55, 3.2, 90, PLACES_IN[1][4] },
            { 3.75, 1.75, 90, PLACES_IN[2][4], seat = { 4.45, 1.75, 0.45, PLACES_IN[2].seat[4] } },
            { 3.75, 2.45, 90, PLACES_IN[2][4], seat = { 4.45, 2.45, 0.45, { 0xDCB81ADD } } },
            { 3.75, 3.15, 90, PLACES_IN[3][4], seat = { 4.45, 3.15, 0.45, PLACES_IN[3].seat[4] } },
            { 3.3, 1.5, 0, PLACES_IN[2][4], seat = { 3.3, 0.81, 0.45, { 0xDCB81ADD } } }, -- the armchair beside the window
        },
        { -3.3, -1.1, 180, SMOKE[4] }, { -1.92, -1.4 }, { -1.92, 1 }, { 0, 5.3, 0 },
        { side = 5.1, deep = 8.7, door = -1.92, half = 0.34, walk = { -2.95, 2.7, 3.8, 4.6 }, back = 0.15, reach = 1.6 },
    },
}
local function use(i)
    LAMPS, GLOW, DECOR, PEOPLE, PLACES_IN, SMOKE, FRONT, INSIDE, SPOT, ROOM = table.unpack(PLAN[i] or PLAN[1])
end
local RING, RING_POWER, KEY, KEY_POWER = 2.2, 7000, 2.4, 16000
local talk = { start = nil, mode = 0, row = nil, turn = nil, cam = nil, look = 0 } -- mode: of Nosee Ink, 0 while no tattoo session runs
local crew = { shop = nil, look = 1.5, list = {}, late = {}, lost = {}, out = {}, quiet = {}, told = false } -- lost: asked for and not found in time
local decor = { shop = nil, clock = 0, look = 0, told = false, items = {}, held = {}, late = {} }
decor.look = 1.5 -- an earlier load of this script may have deleted its objects just now
local lit, lit_near, lit_in, lamp_error = nil, false, 0, false
local furnished = false -- near enough for the furniture; the people come from even further away
local function call(name, sig, ...)
    return pcall(vise.native.call, name, sig, ...)
end
local function where()
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if not ok or ped == nil then
        return nil
    end
    local ok2, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    if not ok2 or type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then
        return nil
    end
    return { x = x, y = y, z = z }
end
local function far(me, p)
    return math.sqrt((me.x - p[4]) ^ 2 + (me.y - p[5]) ^ 2)
end
local function hide(name, x, y, z)
    for _, d in ipairs(hidden) do
        if math.abs(d[2] - x) + math.abs(d[3] - y) + math.abs(d[4] - z) < 0.1 and d[1] == vise.mm3_64(name) then
            return true
        end
    end
    local ok, why = pcall(function()
        local h = vise.mm3_64(name)
        vise.native.call("ENTITY::CREATE_MODEL_HIDE", "v3,f32,u64,b,b->", x, y, z, 1.0, h, true, false)
        hidden[#hidden + 1] = { h, x, y, z }
    end)
    vise.log(string.format("[nosee_ink_studio] kapi %s %.2f %.2f %.2f %s", name, x, y, z, ok and "gizlendi" or tostring(why)))
    return ok
end
local function unhide()
    for _, d in ipairs(hidden) do
        call("ENTITY::REMOVE_MODEL_HIDE", "v3,f32,u64,b,b->", d[2], d[3], d[4], 1.0, d[1], true, false)
    end
    hidden = {}
end
local function put(x, y, z)
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if not ok or ped == nil then
        return false
    end
    call("STREAMING::REQUEST_COLLISION_AT_COORD", "v3->", x, y, z)
    return (call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", ped, x, y, z, false, false, false, 0.0))
end
-- Out in the dark the game opens its eye wide and the lit shop turns into a white patch. So seen from outside at night the
-- lamps burn lower, less and less with the distance; inside and by day they keep their power.
local dim = { now = 1, to = 1, look = 0 }
local function dim_lamps(dt, i)
    dim.look = dim.look - dt
    if dim.look <= 0 then
        dim.look = 0.2
        local me = where()
        local ok, hour = call("CLOCK::GET_CLOCK_HOURS", "->i32")
        local ok2, minute = call("CLOCK::GET_CLOCK_MINUTES", "->i32")
        dim.to = 1
        if me ~= nil and i ~= nil and ok and type(hour) == "number" then
            local t = hour + (ok2 and type(minute) == "number" and minute or 0) / 60
            local night = math.max(0, math.min(1, t >= 12 and (t - 18) / 2 or (7 - t) / 1.5))
            local p, d = SHUT[i], INWARD[i]
            local x, y = me.x - p[4], me.y - p[5]
            local deep, side = x * d[1] + y * d[2], math.abs(x * d[2] - y * d[1])
            if deep < 0 or side > 6 then
                local away = math.max(math.max(-deep, side - 6) - 2, 0) -- full from two metres before the door
                local low = away < 3 and 0.3 ^ (away / 3) or 0.3 * (0.05 / 0.3) ^ math.min(1, (away - 3) / 12)
                dim.to = low ^ night
            end
        end
    end
    -- Quickly up on the way in, slowly down on the way out; by ratio, as the eye sees it.
    dim.now = dim.now * (dim.to / dim.now) ^ math.min(1, dt * (dim.to > dim.now and 4 or 0.6))
end
local function draw_light(p, d, deep, side, high, c, range, power)
    local ok, why = pcall(vise.native.call, "GRAPHICS::DRAW_LIGHT_WITH_RANGE", "v3,i32,i32,i32,f32,f32->",
        p[4] + d[1] * deep + d[2] * side, p[5] + d[2] * deep - d[1] * side, p[6] + high, c[1], c[2], c[3], range, dim.now > 0.99 and power or power * dim.now)
    if not ok then
        lamp_error = true
        vise.log("[nosee_ink_studio] isik hatasi " .. tostring(why))
    end
    return ok
end
-- A full colour from its place in the colour circle (0..1).
local function hue(h)
    local c = {}
    for i, shift in ipairs({ 0, 4, 2 }) do
        local k = math.abs((h * 6 + shift) % 6 - 3) - 1
        c[i] = math.floor(math.max(0, math.min(1, k)) * 255 + 0.5)
    end
    return c
end
-- Lights live for one frame, so they are drawn again in each one while the player is near.
local function draw_lamps(dt)
    lit_in = lit_in - dt
    if lit_in <= 0 then
        lit_in = 0.5
        local me = where()
        local now = nil
        if me ~= nil then
            for i, p in ipairs(SHUT) do
                -- people and furniture come from further away than the light, so that all is there when the player arrives
                local d = far(me, p)
                if d < (i == lit and 130 or 110) then
                    now, lit_near, furnished = i, d < 45, d < (furnished and 95 or 80)
                    break
                end
            end
        end
        if now ~= lit and now ~= nil then
            use(now)
            vise.log("[nosee_ink_studio] isik K" .. now)
        end
        lit = now
    end
    if lit == nil or not lit_near or lamp_error then
        return
    end
    local p, d = SHUT[lit], INWARD[lit]
    for _, l in ipairs(LAMPS) do
        if not draw_light(p, d, l[1], l[2], l[3], { l[6], l[7], l[8] }, l[5], l[4]) then
            return
        end
    end
    glow.time = glow.time + dt
    if talk.mode == 0 then
        for i, l in ipairs(GLOW) do
            if not draw_light(p, d, l[1], l[2], l[3], hue((l[4] + glow.time / 24) % 1), 3, GLOW_POWER) then
                return
            end
        end
    end
    if crew.shop == nil then
        return
    elseif talk.mode == 0 then
        for _, l in ipairs(WORK) do
            if not draw_light(p, d, SPOT[2] + l[1], SPOT[1] + l[2], l[3], { 226, 238, 255 }, 4, WORK_POWER) then
                return
            end
        end
        return
    end
    local me = where()
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if me == nil or not ok then
        return
    end
    local ok2, h = call("ENTITY::GET_ENTITY_HEADING", "h->f32", ped)
    h = ok2 and type(h) == "number" and h or 0
    local function round(angle, away, up, power)
        call("GRAPHICS::DRAW_LIGHT_WITH_RANGE", "v3,i32,i32,i32,f32,f32->", me.x + math.cos(angle) * away,
            me.y + math.sin(angle) * away, me.z + up, 226, 238, 255, 7, power)
    end
    if talk.cam ~= nil then
        round(h + math.atan2(talk.cam.py, talk.cam.px), KEY, 0.7, KEY_POWER)
    end
    for i = 0, 5 do
        round(h + i * math.pi / 3, RING, i % 2 == 0 and 1.1 or -0.1, RING_POWER)
    end
end
-- Long frames go to the log together with what this script did last: this tells whether a stutter comes from here.
local pace = { usual = 0.016, long = false, told = 0, last = "-" }
local function watch_frames(dt)
    pace.long = dt > 0.03 and dt > pace.usual * 2.5
    pace.usual = pace.usual + (math.min(dt, 0.1) - pace.usual) * 0.05
    if dt > 0.2 and pace.told < 60 then
        pace.told = pace.told + 1
        vise.log(string.format("[nosee_ink_studio] takilma %.2f sn, son is: %s", dt, pace.last))
    end
end
-- The model is loaded in the background first. Making an object of a model that is not there yet stops the game until it is.
local function model_ready(s, clock)
    if s.called == nil then
        s.called = clock
        call("STREAMING::REQUEST_MODEL", "u64->", s.model)
        return false
    end
    local ok, loaded = call("STREAMING::HAS_MODEL_LOADED", "u64->b", s.model)
    return ok and loaded == true or clock - s.called > 8
end
-- One object is asked for at its spot and found there a moment later: the game gives no handle for a new object.
local function find_piece(s)
    local reach = s.beside and 0.11 or (s.wide or s.low > 0.3) and 1.5 or 0.06 -- a model that floats above its origin is only found from further away
    local ok, h = call("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", "v3,f32,u64,u64,b->h", s.x, s.y, s.z, reach, s.model, 0, true)
    if not ok or type(h) ~= "string" or not vise.native.handle_valid(h) then
        ok, h = call("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", "v3,f32,u64,u64,b->h", s.x, s.y, s.z, reach, s.model, 0, false)
    end
    if ok and type(h) == "string" and vise.native.handle_valid(h) and not decor.held[h] then
        return h
    end
end
local function drop_piece(h)
    local ok, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", h)
    if ok and there == false then
        return
    end
    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    call("OBJECT::DELETE_OBJECT", "buf->", buffer.fromstring(h))
end
local function exists(h) -- loading a save takes all objects away without a word
    local ok, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", h)
    return not ok or there ~= false
end
local function clear_decor()
    local n = 0
    for _, s in ipairs(decor.items) do
        -- one that was asked for and came unseen goes too
        local h = s.h or s.asked and find_piece(s)
        if h then
            drop_piece(h)
            n = n + 1
        elseif s.asked then
            s.wait = 30 -- still on its way: deleted when it comes
            decor.late[#decor.late + 1] = s
        end
    end
    if n > 0 then
        vise.log("[nosee_ink_studio] dekor kaldirildi: " .. n)
        decor.look = 1.5 -- deleted objects are still found for a moment and must not be taken for new ones
    end
    decor.shop, decor.items, decor.held, decor.told = nil, {}, {}, false
end
local function start_decor(i)
    clear_decor()
    local a = ANCHOR[i]
    local turn = math.rad(a[4])
    local c, s = math.cos(turn), math.sin(turn)
    for _, d in ipairs(DECOR) do
        local head = turn + math.rad(d[5])
        decor.items[#decor.items + 1] = {
            name = d[1], model = vise.mm3_64(d[1]), tries = 0, shop = i,
            high = d[4], x = a[1] + d[2] * c - d[3] * s, y = a[2] + d[2] * s + d[3] * c, z = a[3] + d[4], low = d[6], tint = d[7] or 0,
            head = math.atan2(math.sin(head), math.cos(head)), -- radians, as the game wants it
        }
    end
    decor.shop, decor.told, decor.clock = i, false, 0
end
-- The closed doors of the game can come back when the city is loaded anew, and then nothing tells us: they are not objects
-- that can be found. So whoever is near has them hidden again and again. The order takes effect at once and does nothing to
-- a door that is hidden already. It hides everything of that model there, ours too, so ours may not be of the same one.
local shut_look = 0
local function watch_shut(dt)
    shut_look = shut_look - dt
    if shut_look > 0 or not opened then
        return
    end
    shut_look = 1
    local me = where()
    for i, p in ipairs(SHUT) do
        if me ~= nil and far(me, p) < 60 then
            for _, d in ipairs(p[7]) do -- taken back first, so that there is always only one order
                local model = vise.mm3_64(d[1])
                call("ENTITY::REMOVE_MODEL_HIDE", "v3,f32,u64,b,b->", d[2], d[3], d[4], 1.0, model, true, false)
                call("ENTITY::CREATE_MODEL_HIDE", "v3,f32,u64,b,b->", d[2], d[3], d[4], 1.0, model, true, false)
            end
        end
    end
end
-- When all is in place, one piece after the other is looked at, each about every six seconds: one that the game has taken
-- away meanwhile is made again (five times at most).
local function missing()
    decor.at = (decor.at or 0) % #decor.items + 1
    local s = decor.items[decor.at]
    if s.h == nil or (s.again or 0) >= 5 then
        return false
    end
    local ok, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", s.h)
    if not ok or there ~= false then
        return false
    end
    vise.log("[nosee_ink_studio] esya yenileniyor " .. s.name)
    decor.held[s.h] = nil
    s.h, s.asked, s.called, s.given_up, s.swung, s.tries, s.again = nil, nil, nil, nil, nil, 0, (s.again or 0) + 1
    decor.told, decor.clock = false, 0
    return true
end
-- A few models are on their way at once, and only one object is made at a time; after a long frame there is a pause. Nothing is put where the player stands.
local function furnish(dt)
    local want = furnished and lit ~= nil and ANCHOR[lit] ~= nil and lit or nil
    if want ~= decor.shop then
        if want == nil then
            return clear_decor()
        end
        start_decor(want)
    end
    decor.look = math.min(decor.look, 1.5) - dt
    if decor.look > 0 then
        return
    end
    decor.look = pace.long and 0.3 or 0.05
    for i = #decor.late, 1, -1 do
        local s = decor.late[i]
        local mine = s.shop == want -- a new start in the same shop takes them over at its first look
        local h = not mine and find_piece(s)
        if h then
            drop_piece(h)
        end
        s.wait = s.wait - 0.05
        if mine or h or s.wait <= 0 then
            table.remove(decor.late, i)
        end
    end
    if want == nil then
        return
    end
    if decor.told and not missing() then
        return
    end
    decor.clock = decor.clock + 0.05
    local me = where()
    if me == nil then
        return
    end
    local waiting, left, made = 0, 0, false
    for _, s in ipairs(decor.items) do
        if s.h == nil and not s.given_up then
            left = left + 1
            if s.asked or s.tries == 0 and not s.seen then
                s.seen = true -- the first look takes over what an earlier load of this script left
                local h = find_piece(s)
                if h then
                    s.h, s.asked = h, nil
                    decor.held[h] = true
                    if s.called ~= nil then
                        call("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", s.model)
                    end
                    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
                    -- Place and heading in one order: with SET_ENTITY_HEADING alone the bulb of a lamp stays where it was.
                    local ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
                    if not (ok and type(x) == "number" and call("ENTITY::_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET", "h,v3,f32,b,b,f32->", h, x, y, z, s.head, false, false, 0)) then
                        call("ENTITY::SET_ENTITY_HEADING", "h,f32->", h, s.head)
                    end
                    call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, true)
                    call("OBJECT::SET_OBJECT_TINT_INDEX", "h,i32->", h, s.tint)
                elseif s.asked and decor.clock - s.asked > 12 then
                    s.asked = nil
                    s.given_up = s.tries >= 2
                end
            end
            if s.asked then
                waiting = waiting + 1
            elseif s.h == nil and not s.given_up and waiting < 5 and math.sqrt((me.x - s.x) ^ 2 + (me.y - s.y) ^ 2) > 0.9 then
                waiting = waiting + 1
                if not made and model_ready(s, decor.clock) then
                    made, pace.last = true, "esya " .. s.name
                    local ok, queued = call("VISE::_CREATE_OBJECT", "u64,v3,b->i32", s.model, s.x, s.y, s.z + s.low, false)
                    if ok and queued ~= 0 then
                        s.asked, s.tries = decor.clock, s.tries + 1
                    elseif not ok then
                        s.given_up = true
                    end
                end
            end
        end
    end
    if left == 0 then
        decor.told = true
        local n, bad = 0, {}
        for _, s in ipairs(decor.items) do
            if s.h then
                n = n + 1
            else
                bad[#bad + 1] = s.name
            end
        end
        vise.log(string.format("[nosee_ink_studio] dekor K%d konan=%d sure=%.0f gelmeyen=%d %s", want, n, decor.clock, #bad, table.concat(bad, " ")))
    end
end
-- The signs and the lettering on the two windows: our logo inside models the map does not use
-- (made by the setup). They belong to the street, so they hang long before the player is at the door.
-- model, metres to the right, metres into the shop (the street is negative), metres above the floor, lowest point, heading, true: another of the same model is right beside it
local SIGNS = {
    -- front: over the awning, far enough to the left to cover the old name painted on the wall
    { "dummy_lightrig_01", -1.07, -0.3, 4.02, 0.0000, 0 },
    { "le_screen_b_weazelnews_bg_center_screen", -1.07, -0.33, 4.72, -1.0408, 0 },
    { "le_z_sb01_led_strip_01a", -2.96, -0.3525, 4.04, 0.0000, 0 }, -- the LED line: two halves
    { "le_z_sb01_led_strip_01a", 0.82, -0.3525, 4.04, 0.0000, 180 },
    -- side wall, where the old banner hung
    { "prop_am_code_block_5x5", 5.144, 2.252, 2.45, -0.0000, 77.5 },
    { "le_screen_b_weazelnews_bg_center_screen", 5.173, 2.245, 3.15, -1.0408, 77.5 },
    { "le_z_sb01_led_strip_01a", 5.170, 2.129, 2.47, 0.0000, 77.5, true },
    { "le_z_sb01_led_strip_01a", 5.220, 2.353, 2.47, 0.0000, 257.5, true },
    -- over the old sign that sticks out into the street
    { "prop_am_code_block_1x1", -7.007, -0.87, 3.995, -0.0000, 0 },
    { "le_screen_b_megamundo_screen_01", -7.007, -0.87, 4.505, -0.6110, 0 },
    -- windows
    { "mint_gun_branding_06a", -1.555, -0.035, 1.85, -0.5475, 0 },
    { "mint_gun_branding_06a", 1.63, -0.035, 1.85, -0.5475, 0 },
    -- the empty room; the game's furnished one goes when it is there
    { "prop_am_veh_dump_batch_slod", 0.1319, 4.1195, 0.1190, -1.4136, 0 },
}
-- The second studio: raised letters straight on the wall over the window, and one lettering on the middle pane. Its room
-- (made by the setup) belongs here too, because it is seen from the street; it replaces the shop model of the
-- game, which stands in twenty other places and is only taken away here.
local SIGNS_BIG = {
    { "prop_am_veh_flatdeck_batch_slod", 0, 0, 0, -4.6462, 0 },
    { "le_screen_b_megamundo_screen_02", 0.05, -0.15, 3.9, -0.611, 0 },
    { "mint_gun_branding_06a", 0.64, 0.015, 1.85, -0.5475, 0 },
    { "le_screen_b_megamundo_screen_03", -0.32, -4.41, 1.8435, -0.611, 0 }, -- upright, on the pillar in the street
}
local BANNER = { "sn_44_buildings_cloth", -1221.8601, 677.9011, 6.3665, nil, "0xEB0547B5639E4B9B" } -- the old shop's banner, a model of its own
local SIGN_NEAR, SIGN_FAR = 110, 130 -- the letters are drawn up to 100 m away
local signs = { up = nil, items = {}, look = 1.5, clock = 0, told = false, bare = {} }
-- A soft purple light on the boards from far enough away that no single lamp shows as a spot: metres into the shop, to the right, height
local SIGN_GLOW = { { -2.4, -3.0, 4.9 }, { -2.4, 0.9, 4.9 }, { 1.8, 7.1, 3.3 } }
-- The map keeps a rough far copy of a shop as a second model; it shows as soon as the near one is hidden. Its name is not
-- known, only its hash from the map files sb_40_lod_41_409_609 and sn_44_lod_12_228_333.
-- shop -> its signs, light on them and its power, the models of the map that have to go: name, place, the sign that must be there first, hash of the far copy; which sign is the room
local HUNG = {
    { SIGNS, SIGN_GLOW, 600, { BANNER, { "prefab_am_fakeint_tattoo_5m", -1220.1049, 683.7845, 3.3016, 13, "0x427E651758F6A813" } }, 13 },
    { SIGNS_BIG, { { -1.7, -1.1, 3.8 }, { -1.7, 1.2, 3.8 }, { -6.2, -0.32, 2.4 } }, 300,
        { { "prefab_am_fakeint_retail_generic_10m", 1981.1, -150.59, 1.83, 1, "0x74CB398D770255BF" } }, 1 },
}
local function sign_glow()
    if not signs.up or not signs.told or lamp_error or talk.mode ~= 0 then
        return
    end
    local w = HUNG[signs.up]
    for _, g in ipairs(w[2]) do
        if not draw_light(SHUT[signs.up], INWARD[signs.up], g[1], g[2], g[3], { 190, 130, 255 }, 5, w[3]) then
            return
        end
    end
end
local function clear_signs()
    for _, s in ipairs(signs.items) do
        local h = s.h or s.asked and find_piece(s)
        if h then
            drop_piece(h)
        end
    end
    for b in pairs(signs.bare) do
        call("ENTITY::REMOVE_MODEL_HIDE", "v3,f32,u64,b,b->", b[2], b[3], b[4], 1.0, vise.mm3_64(b[1]), true, false)
        if b[6] then
            call("ENTITY::REMOVE_MODEL_HIDE", "v3,f32,u64,b,b->", b[2], b[3], b[4], 1.0, b[6], true, false)
        end
    end
    signs.bare = {}
    signs.up, signs.items, signs.look = nil, {}, 1.5
end
-- The studio on the map and the minimap: the N of the logo, in the game's own list of tattoo shops
local STYLE_TATTOO = 0x3A9ED049 -- BLIP_STYLE_STORE_TATTOO
local WHITE = 0x3E772F40 -- the game's blip modifier that only sets a white colour
local pin = { ui = nil, ids = {}, wait = 3, tries = 0, told = nil }
local function pin_trouble(what, why)
    local text = what .. tostring(why)
    if text ~= pin.told then -- once for each reason
        pin.told = text
        vise.log("[nosee_ink_studio] " .. text)
    end
    if string.find(text, "unavailable", 1, true) then
        pin.tries = pin.tries - 1 -- the game is not ready yet: says nothing about the icon
    end
end
-- A row of our own in the list left of the pause map, with both studios in it. The game fills its own list of tattoo shops
-- from its map script and takes no marks of ours there. A blip of the row's style is seen only through the row, so these are
-- beside the ones above, not in their place. ViceHook has no such rows.
local listed = { row = nil, style = nil, ids = {}, wait = 2, tries = 0, told = nil }
local NAMES = { "Nosee Ink Northside", "Nosee Ink Beachside" }
local function gone(id) -- loading a save may have cleared it
    local ok, x, y = call("MAP::GET_BLIP_COORDS", "i32->v3", id)
    return ok and type(x) == "number" and x == 0 and y == 0
end
local function unlist()
    if pin.ui == nil then
        return
    end
    for _, id in pairs(listed.ids) do
        pcall(pin.ui.map.remove_blip, id)
    end
    listed.ids = {}
    if listed.style ~= nil then
        pcall(pin.ui.map.remove_style, "nosee_ink_list")
    end
    if listed.row ~= nil then
        pcall(pin.ui.map.remove_row, "nosee_ink_row")
    end
    listed.row, listed.style = nil, nil
end
-- Before VISE 0.9.8 the row comes up but its panel keeps what the row before it showed ("strip update skipped").
-- vise.version() says 0.2.0 in all of them, so this looks for app_dot, which came with the repair.
local function rows_work()
    local ok, found = pcall(function() return type(vise.gameui.phone.app_dot) == "function" end)
    return ok and found
end
local function list_them(dt)
    if listed.works == nil then
        listed.works = rows_work()
    end
    local map = pin.ui ~= nil and pin.ui.map or nil
    if not listed.works or map == nil or pin.sprite == nil or type(map.row) ~= "function" or type(map.style) ~= "function" then
        return
    end
    listed.wait = listed.wait - dt
    if listed.wait > 0 or where() == nil then
        return
    end
    listed.wait = listed.tries < 12 and 5 or 20
    local function trouble(what, ok, why, got)
        local text = what .. tostring(ok and why or got)
        listed.tries = listed.tries + 1
        if text ~= listed.told then
            listed.told = text
            vise.log("[nosee_ink_studio] liste: " .. text)
        end
    end
    if listed.row == nil then
        local ok, row, why = pcall(map.row, "nosee_ink_row", { label = "Nosee Ink Tattoos", image = "nosee_ink/harita_n.png" })
        if not ok or type(row) ~= "number" then
            return trouble("satir olmadi: ", ok, why, row)
        end
        listed.row = row
    end
    if listed.style == nil then
        local ok, style, why = pcall(map.style, "nosee_ink_list", { parent = STYLE_TATTOO, sprite = pin.sprite, category = listed.row })
        if not ok or type(style) ~= "number" then
            return trouble("tur olmadi: ", ok, why, style)
        end
        listed.style = style
    end
    for i, p in ipairs(SHUT) do
        if listed.ids[i] ~= nil and gone(listed.ids[i]) then
            pcall(map.remove_blip, listed.ids[i])
            listed.ids[i] = nil
        end
        if listed.ids[i] == nil then
            local ok, id, why = pcall(map.blip, { x = p[4], y = p[5], z = p[6] }, { style = listed.style, text = NAMES[i] })
            if not ok or type(id) ~= "number" then
                return trouble("isaret olmadi: ", ok, why, id)
            end
            listed.ids[i] = id
            vise.log("[nosee_ink_studio] listede: K" .. i .. " " .. id)
        end
    end
    listed.tries = 0
end
local function unpin()
    if pin.ui == nil then
        return
    end
    unlist()
    for _, id in pairs(pin.ids) do
        pcall(pin.ui.map.remove_blip, id)
    end
    pin.ids = {}
    pcall(pin.ui.map.remove_sprite, "nosee_ink_n")
    pin.sprite = nil
end
local function on_map(dt)
    if pin.ui ~= nil then
        pcall(pin.ui.update)
    end
    pin.wait = pin.wait - dt
    if pin.wait > 0 or pin.off or where() == nil then
        return
    end
    pin.wait = pin.tries < 12 and 5 or 20 -- it never gives up
    local missing = {}
    for i in ipairs(SHUT) do
        local id = pin.ids[i]
        if id ~= nil then
            if gone(id) then
                pcall(pin.ui.map.remove_blip, id)
                pin.ids[i] = nil
            end
        end
        if pin.ids[i] == nil then
            missing[#missing + 1] = i
        end
    end
    if #missing == 0 then
        return
    end
    pin.tries = pin.tries + 1
    if pin.ui == nil then
        local ok, ui = pcall(require, "game_ui")
        if not ok or type(ui) ~= "table" or type(ui.map) ~= "table" then
            pin.off = true
            return vise.log("[nosee_ink_studio] harita: game_ui yok: " .. tostring(ui))
        end
        pin.ui = ui
        pcall(ui.update)
    end
    local map = pin.ui.map
    -- In the game's own icon frame, as the pause map draws the other shops; a plain shape if that fails three times.
    local look = { image = "nosee_ink/harita_n.png", fit = "cover", ground = 0x121216, rim = 0, rim_color = 0x121216 }
    if pin.tries <= 3 then
        look.frame = "bank"
    else
        look.shape = "rounded"
    end
    local ok, sprite, why = pcall(map.sprite, "nosee_ink_n", look)
    if not ok or sprite == nil then
        return pin_trouble("harita simgesi olmadi: ", ok and why or sprite)
    end
    pin.sprite = sprite
    -- The game's own style, not one made from it: blip_data.zmt has it always shown on the pause map, among the tattoo
    -- shops. With a style of our own the icon was only on the minimap.
    for _, i in ipairs(missing) do
        local p = SHUT[i]
        local ok3, id, why3 = pcall(map.blip, { x = p[4], y = p[5], z = p[6] }, { style = STYLE_TATTOO, sprite = sprite, text = NAMES[i] })
        if not ok3 or id == nil then
            return pin_trouble("harita isareti olmadi: K" .. i .. " ", ok3 and why3 or id)
        end
        call("0x40E921D099D2C9B5", "i32,u32->b", id, WHITE) -- BLIP_ADD_MODIFIER: not in the shops' colour
        pin.ids[i] = id
        vise.log("[nosee_ink_studio] haritada: K" .. i .. " " .. id .. (look.frame and " cerceveli" or " sade"))
    end
    pin.tries = 0
end
local function put_up(s, clock)
    local h = find_piece(s)
    if h then
        s.h = h
        call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
        if not call("ENTITY::_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET", "h,v3,f32,b,b,f32->", h, s.x, s.y, s.z, s.head, false, false, 0) then
            call("ENTITY::SET_ENTITY_HEADING", "h,f32->", h, s.head)
        end
        call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", h, true)
        -- These are only looked at: what one stands on and bumps into are the collision files of the map. The models they
        -- borrow their names from may be solid, which made the player duck and the customers walk into the walls.
        local ok, why = call("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", h, false, false, false)
        if not ok then
            vise.log("[nosee_ink_studio] carpisma kapanmadi: " .. tostring(why))
        end
    elseif (s.asked == nil or clock - s.asked > 12) and not signs.made and model_ready(s, clock) then
        signs.made, pace.last = true, "tabela " .. tostring(s.name or s.model)
        s.tries = s.tries + 1
        if s.tries < 4 then
            local ok, queued = call("VISE::_CREATE_OBJECT", "u64,v3,b->i32", s.model, s.x, s.y, s.z + s.low, false)
            s.asked = ok and queued ~= 0 and clock or nil
        end
    end
end
local function hang(dt)
    signs.look = signs.look - dt
    if signs.look > 0 then
        return
    end
    signs.look = signs.told and 0.25 or 0.1
    local me = where()
    if me == nil then
        return
    end
    -- The room itself is gone: a save was loaded. The game has its own shop, its doors and its furniture back, and ours is
    -- no more, so all of it is made anew.
    local room = signs.up and signs.items[HUNG[signs.up][5]] or nil
    if room ~= nil and room.h ~= nil and not exists(room.h) then
        return signs.anew()
    end
    local function away(i)
        return math.sqrt((me.x - ANCHOR[i][1]) ^ 2 + (me.y - ANCHOR[i][2]) ^ 2)
    end
    if signs.up and (away(signs.up) > SIGN_FAR) then
        return clear_signs()
    elseif not signs.up then
        local near = nil
        for i in ipairs(HUNG) do
            near = away(i) <= SIGN_NEAR and i or near -- the shops are far apart, so there is only one
        end
        if near == nil then
            return
        end
        local a = ANCHOR[near]
        local turn = math.rad(a[4])
        local c, s = math.cos(turn), math.sin(turn)
        for _, g in ipairs(HUNG[near][1]) do
            signs.items[#signs.items + 1] = { name = g[1], model = vise.mm3_64(g[1]), x = a[1] + g[2] * c - g[3] * s, y = a[2] + g[2] * s + g[3] * c, z = a[3] + g[4], low = g[5], tries = 0, wide = true, beside = g[7], head = math.atan2(math.sin(turn + math.rad(g[6])), math.cos(turn + math.rad(g[6]))) } -- the others of one model are at least 3 m apart
        end
        signs.up, signs.told, signs.clock = near, false, 0
    end
    for _, b in ipairs(HUNG[signs.up][4]) do
        if not signs.bare[b] and (b[5] == nil or signs.items[b[5]].h ~= nil) then
            signs.bare[b] = call("ENTITY::CREATE_MODEL_HIDE", "v3,f32,u64,b,b->", b[2], b[3], b[4], 1.0, vise.mm3_64(b[1]), true, false) or nil
            if b[6] then
                call("ENTITY::CREATE_MODEL_HIDE", "v3,f32,u64,b,b->", b[2], b[3], b[4], 1.0, b[6], true, false)
            end
        end
    end
    signs.clock = signs.clock + signs.look
    local left, n = 0, 0
    signs.made = pace.long -- one in each look
    for _, s in ipairs(signs.items) do
        if s.h == nil and s.tries < 4 then
            put_up(s, signs.clock)
        end
        if s.h then
            n = n + 1
        elseif s.tries < 4 then
            left = left + 1
        end
    end
    if left == 0 and not signs.told then
        signs.told = true
        vise.log(string.format("[nosee_ink_studio] tabela K%d konan=%d/%d uzaklik=%.0f sure=%.0f", signs.up, n, #signs.items, away(signs.up), signs.clock))
    end
end
-- Floor, wall and ceiling: thin sheets just in front of the old surfaces. Only looked at, see put_up. For each studio:
-- model, metres to the right, into the shop, up, lowest point.
local SKINS = {
    { { "prop_am_veh_torlan_batch_slod", 0.0087, 4.3024, 0.0198, -2.1586 }, { "prop_am_veh_fortune_batch_slod", 0.0240, 4.3000, 2.9410, -3.6554 }, { "prop_am_veh_dibnah_batch_slod", 0.0436, 3.5620, 1.4853, -2.8556 } },
    { { "prop_am_veh_torlan_batch_slod", -2.4598, 4.3024, 0.0198, -2.1586 }, { "prop_am_veh_torlan_batch_slod", 2.5152, 4.3024, 0.0198, -2.1586 },
        { "prop_am_veh_fortune_batch_slod", -2.4445, 4.3000, 3.1910, -3.6554 }, { "prop_am_veh_fortune_batch_slod", 2.5305, 4.3000, 3.1910, -3.6554 },
        { "prop_am_veh_pontoon_batch_slod", 0.0430, 4.2960, 1.5985, -2.4463 } },
}
local skin = { items = {}, shop = nil, look = 0, clock = 0, told = false }
local function strip()
    for _, s in ipairs(skin.items) do
        local h = s.h or s.asked and find_piece(s)
        if h then
            drop_piece(h)
        end
    end
    skin.items = {}
end
function signs.anew()
    vise.log("[nosee_ink_studio] kayit yuklendi, studyo yeniden kuruluyor")
    clear_signs()
    strip()
    clear_decor()
    skin.shop, skin.told, skin.look = nil, false, 1.5
    hidden, opened = {}, false
end
local function dress(dt)
    skin.look, skin.clock = skin.look - dt, skin.clock + dt
    if skin.look > 0 then
        return
    end
    skin.look = 0.25
    local want = decor.shop or signs.up
    if want ~= skin.shop then
        strip()
        skin.shop, skin.told = want, false
        skin.look = 1.5 -- deleted objects are still found for a moment
        if want ~= nil then
            local a = ANCHOR[want]
            local turn = math.rad(a[4])
            local c, n = math.cos(turn), math.sin(turn)
            for _, g in ipairs(SKINS[want]) do
                skin.items[#skin.items + 1] = { name = g[1], model = vise.mm3_64(g[1]), x = a[1] + g[2] * c - g[3] * n, y = a[2] + g[2] * n + g[3] * c, z = a[3] + g[4],
                    low = g[5], tries = 0, wide = true, head = math.atan2(math.sin(turn), math.cos(turn)) }
            end
        end
        return
    end
    if want == nil or skin.told then
        return
    end
    local left, n = 0, 0
    for _, s in ipairs(skin.items) do
        if s.h == nil and s.tries < 4 then
            put_up(s, skin.clock)
        end
        n, left = n + (s.h and 1 or 0), left + ((s.h or s.tries >= 4) and 0 or 1)
    end
    if left == 0 then
        skin.told = true
        vise.log(string.format("[nosee_ink_studio] yuzey K%d konan=%d/%d", want, n, #skin.items))
    end
end
local function taken(h) -- somebody who already has a place in the shop, or is on the way out
    for _, o in ipairs(crew.list) do
        if o.h == h then
            return true
        end
    end
    for _, o in ipairs(crew.out) do
        if o.h == h then
            return true
        end
    end
    for _, o in ipairs(crew.quiet) do
        if o.h == h then
            return true
        end
    end
    return false
end
local function person_near(x, y, z, r)
    local out = buffer.create(16)
    local ok, found = call("PED::GET_CLOSEST_PED", "v3,f32,b,b,buf,b,b,b,b->b", x, y, z, r, true, true, out, true, true, true, true) -- without these, people busy with a scenario are skipped
    if not ok or found ~= true then
        return nil
    end
    local h = buffer.readstring(out, 0, 16)
    if not vise.native.handle_valid(h) or taken(h) then
        return nil
    end
    local ok2, model = call("ENTITY::GET_ENTITY_MODEL", "h->u64", h)
    return ok2 and h or nil, ok2 and tostring(model) or nil
end
-- The game may set a new person down as much as 1.5 m beside the spot or 0.9 m above it, and it names only the closest
-- one to a point: so it is asked around the spot too. Whoever is overlooked stays there unseen and pushes the next one away.
local AROUND = { { 0, 0, 0, 1 }, { 0, 0, 0.9, 1 }, { 0, 0, 0.4, 2 } }
for k = 0, 7 do
    AROUND[#AROUND + 1] = { 1.3 * math.cos(k * math.pi / 4), 1.3 * math.sin(k * math.pi / 4), 0.4, 1.1 }
end
local function find_person(s)
    for _, d in ipairs(AROUND) do
        local h, model = person_near(s.x + d[1], s.y + d[2], s.z + d[3], d[4])
        if h ~= nil and model == tostring(s.model) then
            return h
        end
    end
    return nil
end
local function send_home(h)
    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    call("PED::DELETE_PED", "buf->", buffer.fromstring(h))
end
-- People of ours in the shop whom nobody knows of (they came later than they were waited for): sent home.
local ours = nil
-- The whole room is gone through within some seconds, a few places at a time. Only the closest person to a place is named,
-- so the places lie close together.
local function send_strays_home()
    for _, s in ipairs(crew.list) do
        if s.asked then
            return -- it may be this one
        end
    end
    if ours == nil then
        ours = {}
        for _, d in ipairs(PEOPLE) do
            ours[tostring(vise.mm3_64(d[1]))] = true
        end
        for _, name in ipairs(LOOKS) do
            ours[tostring(vise.mm3_64(name))] = true
        end
        ours[tostring(vise.mm3_64("s_m_x_dt_tattoopatron_00"))] = true
    end
    for i = #crew.lost, 1, -1 do -- did not come in time: may stand in the street unseen
        local s = crew.lost[i]
        local h = find_person(s)
        s.wait = s.wait - 0.25
        if h then
            vise.log("[nosee_ink_studio] gec gelen gonderildi " .. tostring(s.name))
            send_home(h)
        end
        if h or s.wait <= 0 then
            table.remove(crew.lost, i)
        end
    end
    local a = ANCHOR[crew.shop]
    local c, n = math.cos(math.rad(a[4])), math.sin(math.rad(a[4]))
    local wide, long = math.floor(ROOM.side), math.floor(ROOM.deep)
    local across = 2 * wide + 1
    for _ = 1, 5 do
        crew.sweep = ((crew.sweep or -1) + 1) % (across * long)
        local right, deep = crew.sweep % across - wide, crew.sweep // across + 0.5
        local h, model = person_near(a[1] + right * c - deep * n, a[2] + right * n + deep * c, a[3] + 1.3, 1.2)
        if h ~= nil and ours[model] then
            vise.log(string.format("[nosee_ink_studio] sahipsiz kisi gonderildi %s sag %.1f ic %.1f", model, right, deep))
            send_home(h)
        end
    end
end
-- The other one of Jason and Lucia, when they come along. They are the game's own: never made, kept or taken away here, only
-- walked to a seat and out again, and left alone at once in a fight, for a car, or when the player changes to them.
-- with: near the shop together; inn: the player is inside; stay: seconds of that; off: not again before the player goes out
local mate = { with = false, inn = false, stay = 0, off = false, fails = 0, now = nil }
function mate.leave_alone(why)
    if mate.now ~= nil then
        call("TASK::CLEAR_PED_TASKS", "h,b,b->", mate.now.h, false, false)
        vise.log("[nosee_ink_studio] yol arkadasi serbest: " .. why)
    end
    mate.now = nil
end
local function clear_crew()
    mate.leave_alone("dukkan kapandi")
    mate.with, mate.inn, mate.stay, mate.off, mate.fails = false, false, 0, false, 0
    local n = 0
    for _, s in ipairs(crew.list) do
        local h = s.h or s.asked and find_person(s)
        if h then
            send_home(h)
            n = n + 1
        elseif s.asked then
            s.wait = 30 -- still on the way: sent home on arrival
            crew.late[#crew.late + 1] = s
        end
    end
    if n > 0 then
        vise.log("[nosee_ink_studio] kisiler gitti: " .. n)
    end
    for _, o in ipairs(crew.out) do
        send_home(o.h)
    end
    crew.out = {}
    for _, q in ipairs(crew.quiet) do
        mate.release(q)
    end
    crew.quiet = {}
    for _, s in ipairs(crew.lost) do
        s.wait = 30
        crew.late[#crew.late + 1] = s
    end
    crew.shop, crew.list, crew.lost, crew.sweep, crew.told, crew.look = nil, {}, {}, nil, false, 1.5
end
local function start_crew(i)
    clear_crew()
    local a = ANCHOR[i]
    local turn = math.rad(a[4])
    local c, s = math.cos(turn), math.sin(turn)
    for _, d in ipairs(PEOPLE) do
        local head = turn + math.rad(d[4])
        crew.list[#crew.list + 1] = {
            name = d[1], model = vise.mm3_64(d[1]), act = d[5], tries = 0, clock = 0,
            place = d[6], left = d[6] and 20 + 20 * #crew.list or nil, -- customers: which place, seconds until they do something else
            x = a[1] + d[2] * c - d[3] * s, y = a[2] + d[2] * s + d[3] * c, z = a[3] + 1,
            head = math.atan2(math.sin(head), math.cos(head)),
        }
        call("STREAMING::REQUEST_MODEL", "u64->", vise.mm3_64(d[1]))
    end
    crew.shop, crew.age = i, 0
end
-- No artist, no tattoo: when the game does not bring theirs, somebody else takes the place, and the next time theirs again.
local STAND_IN = vise.mm3_64("s_m_x_dt_tattoopatron_00")
local function stand_in(s)
    s.own = s.own or s.model
    s.model = s.model == s.own and STAND_IN or s.own
    vise.log("[nosee_ink_studio] dovmeci gelmedi, sirada " .. (s.model == s.own and "kendisi" or "yedek"))
end
-- They count as the player's own people and neither fight nor run. The game may forget this, so it is said again and again.
local function befriend(h)
    call("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", h, true)
    call("PED::SET_PED_FLEE_ATTRIBUTES", "h,i32,b->", h, 0, false)
    call("PED::SET_PED_COMBAT_ATTRIBUTES", "h,i32,b->", h, 46, false) -- does not fight back
    local ok, me = call("PLAYER::PLAYER_PED_ID", "->h")
    local ok2, group = false, nil
    if ok and me ~= nil then
        ok2, group = call("PED::GET_PED_RELATIONSHIP_GROUP_HASH", "h->u32", me)
    end
    if ok2 and type(group) == "number" and group ~= 0 then
        call("PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", h, group)
    end
end
local function upset(h)
    for _, q in ipairs({ "PED::IS_PED_IN_MELEE_COMBAT", "PED::IS_PED_FLEEING" }) do
        local ok, yes = call(q, "h->b", h)
        if ok and yes == true then
            return true
        end
    end
    local ok, yes = call("PED::IS_PED_IN_COMBAT", "h,h->b", h, string.rep("\0", 16)) -- with anyone
    return ok and yes == true
end
-- Ends what somebody does with the movement the game has for that (they stand up, let the arms down). Cutting it off
-- made them jump. Asked again and again; true when they are free.
local function rise(s)
    if not s.busy then
        return true
    end
    if s.exit == nil then
        s.exit = 0
        call("PED::SET_PED_SHOULD_PLAY_NORMAL_SCENARIO_EXIT", "h->", s.h)
        call("TASK::CLEAR_PED_TASKS", "h,b,b->", s.h, false, false)
        return false
    end
    s.exit = s.exit + 0.25
    local ok, leaving = call("TASK::IS_PED_EXITING_SCENARIO", "h,b->b", s.h, true)
    local ok2, using = call("PED::IS_PED_USING_ANY_SCENARIO", "h,b->b", s.h, true)
    if s.exit < 6 and (ok and leaving == true or ok2 and using == true) then
        return false
    end
    s.exit, s.busy = nil, nil
    return true
end
local function act(s)
    s.busy, s.exit = true, nil
    local p = s.goal or s.place ~= nil and PLACES_IN[s.place] or nil
    if p ~= nil and p.seat ~= nil and not s.no_seat then
        local a = ANCHOR[crew.shop]
        local c, n = math.cos(math.rad(a[4])), math.sin(math.rad(a[4]))
        s.sat, s.sit_check, s.sit = p, 12, p.seat[4][math.random(1, #p.seat[4])]
        call("TASK::TASK_START_SCENARIO_AT_POSITION", "h,u32,v3,f32,i32,b,b,i32,f32,b->", s.h, s.sit,
            a[1] + p.seat[1] * c - p.seat[2] * n, a[2] + p.seat[1] * n + p.seat[2] * c, a[3] + p.seat[3], s.head, -1, true, true, 0, 0.0, false)
        return
    end
    call("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", "h,u32,i32,b,u32,f32,b->", s.h, s.act, -1, true, 0, s.head, false)
end
-- Now and then something else on the same spot, never the same twice in a row.
local function vary(s)
    if s.pending then
        if s.legs ~= nil then
            s.pending = nil
        elseif rise(s) then
            s.pending, s.rest = nil, 3
            act(s)
        end
        return
    end
    if s.sat ~= nil then
        -- sitting has its own small movements; only whether it worked is looked at, once
        if s.sit_check ~= nil then
            s.sit_check = s.sit_check - 0.25
            if s.sit_check <= 0 and s.legs == nil then
                s.sit_check = nil
                local ok, yes = call("PED::IS_PED_USING_SCENARIO_HASH", "h,u32->b", s.h, s.sit)
                vise.log("[nosee_ink_studio] oturma " .. s.name .. " " .. tostring(ok and yes))
                if not ok or yes ~= true then
                    s.sat, s.no_seat = nil, true
                    act(s)
                end
            end
        end
        return
    end
    s.bored = (s.bored or math.random(30, 70)) - 0.25
    if s.bored > 0 or s.legs ~= nil or talk.mode ~= 0 then
        return
    end
    s.bored = math.random(40, 90)
    local acts = s.left == nil and WORKING or s.goal ~= SMOKE and s.place ~= nil and PLACES_IN[s.place][4] or nil
    if acts == nil then
        return
    end
    local n = math.random(1, #acts)
    if acts[n] == s.act then
        n = n % #acts + 1
    end
    s.act, s.rest, s.pending = acts[n], 8, true
end
-- Back to the own spot and the own business at once.
local function calm(s)
    call("TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h,b,b->", s.h, true, true)
    befriend(s.h)
    call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", s.h, s.x, s.y, s.z, false, false, false, 0)
    call("ENTITY::SET_ENTITY_HEADING", "h,f32->", s.h, s.head)
    act(s)
    s.rest = 3 -- seconds before the next look, so that the scenario can begin
end
local function settle(s, h)
    s.h, s.asked, s.tries, s.clock, s.frozen, s.unseen, s.lifted = h, nil, 0, 0, nil, nil, nil
    call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", h, true)
    call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", h, true, true)
    befriend(h)
    call("ENTITY::SET_ENTITY_INVINCIBLE", "h,b->", h, true)
    call("PED::SET_PED_CAN_RAGDOLL", "h,b->", h, false)
    call("STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED", "u64->", s.model)
    local ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if ok and type(x) == "number" and (math.sqrt((x - s.x) ^ 2 + (y - s.y) ^ 2) > 0.3 or type(z) == "number" and math.abs(z - s.z) > 0.3) then
        call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "h,v3,b,b,b,f32->", h, s.x, s.y, s.z, false, false, false, 0)
        call("ENTITY::SET_ENTITY_HEADING", "h,f32->", h, s.head)
        vise.log(string.format("[nosee_ink_studio] kisi yerine kondu %s, %.1f m, yukari %.1f", tostring(s.name), math.sqrt((x - s.x) ^ 2 + (y - s.y) ^ 2), (tonumber(z) or s.z) - s.z))
    end
    if s.coming then
        s.under_way = false -- walks in from the street
    else
        act(s)
    end
end
-- The furniture comes after the people, and what appears where somebody stands may lift them onto it: the artist stood in
-- the air behind the counter. Looked at all the time; true when they were put back on the floor.
local function on_the_floor(s, z)
    if type(z) ~= "number" or s.frozen or s.legs ~= nil or s.sat ~= nil or (s.rest or 0) > 0 or math.abs(z - s.z) < 0.35 then
        return false
    end
    s.lifted = (s.lifted or 0) + 1
    if s.lifted > 20 then
        return false -- something keeps them there: not for ever
    end
    vise.log(string.format("[nosee_ink_studio] kisi yere indirildi %s, yukari %.2f", tostring(s.name), z - s.z))
    calm(s)
    return true
end
-- Customers. They walk in straight lines (the game knows no ways inside a shop that was closed), given relative to a
-- piece of the furniture because that is the only form of this order that is known to work.
local function spot(s, right, deep, head)
    local a = ANCHOR[crew.shop]
    local turn = math.rad(a[4])
    local c, n = math.cos(turn), math.sin(turn)
    s.x, s.y = a[1] + right * c - deep * n, a[2] + right * n + deep * c
    if head ~= nil then
        local h = turn + math.rad(head)
        s.head = math.atan2(math.sin(h), math.cos(h))
    end
end
local function guide_post()
    for _, d in ipairs(decor.items) do
        -- never a door: it moves while they walk and takes the place they walk to along, into the wall
        if d.h ~= nil and not string.find(d.name, "door", 1, true) then
            return d.h
        end
    end
end
-- The next part of the way; true while there is one.
local function next_leg(s)
    if s.sat ~= nil then
        table.insert(s.legs, 1, { s.sat[1], s.sat[2] }) -- first away from the sofa, not through it
        s.sat, s.sit_check = nil, nil
    end
    local leg = table.remove(s.legs, 1)
    if leg == nil then
        return false
    end
    spot(s, leg[1], leg[2], leg[3])
    s.clock, s.leg, s.held = 0, leg, nil
    call("TASK::CLEAR_PED_TASKS", "h,b,b->", s.h, true, true)
    if leg.street then
        call("TASK::TASK_GO_TO_COORD_ANY_MEANS", "h,v3,f32,h,b,u32,f32->", s.h, s.x, s.y, s.z, 1.0, string.rep("\0", 16), false, 0, 0.0)
        return true
    end
    local post = guide_post()
    if post == nil then
        return true -- no furniture: they stay where they are until the time for this part is over
    end
    local ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", post, true)
    local ok2, h = call("ENTITY::GET_ENTITY_HEADING", "h->f32", post)
    if ok and ok2 and type(x) == "number" and type(h) == "number" then
        local dx, dy = s.x - x, s.y - y
        -- when this time is over the game puts them there itself, in plain sight: so it is longer than we wait
        call("TASK::TASK_GO_STRAIGHT_TO_COORD_RELATIVE_TO_ENTITY", "h,h,v3,f32,i32,i32->", s.h, post,
            dx * math.cos(h) + dy * math.sin(h), -dx * math.sin(h) + dy * math.cos(h), s.z - 1 - z, 1.0, 60000, 0)
    end
    return true
end
-- A place in the world as metres to the right and into the shop.
local function in_shop(x, y)
    local a = ANCHOR[crew.shop]
    local turn = math.rad(a[4])
    local c, n = math.cos(turn), math.sin(turn)
    local dx, dy = x - a[1], y - a[2]
    return dx * c + dy * n, -dx * n + dy * c
end
-- Whether somebody who appears at this place could be seen appearing. Unsure counts as seen.
local HALF_VIEW = math.rad(58) -- wider than the picture, for fast turns
local function in_sight(x, y)
    local ok, cx, cy, cz = call("CAMERA::GET_GAMEPLAY_CAM_COORD", "->v3")
    local ok2, _, _, yaw = call("CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2) -- radians
    if not ok or not ok2 or type(cx) ~= "number" or type(yaw) ~= "number" then
        return true
    end
    local dx, dy = x - cx, y - cy
    local far_off = math.sqrt(dx * dx + dy * dy)
    if far_off < 5 then
        return true
    end
    if (-math.sin(yaw) * dx + math.cos(yaw) * dy) / far_off < math.cos(HALF_VIEW) then
        return false
    end
    -- between the shop and the street one only sees through the front
    local ax, ay = in_shop(cx, cy)
    local bx, by = in_shop(x, y)
    local side, deep = ROOM.side + 0.1, ROOM.deep + 0.8
    if (ay > 0.2 and ay < deep and math.abs(ax) < side) ~= (by > 0.2 and by < deep and math.abs(bx) < side) then
        return math.abs(ax + (bx - ax) * ay / (ay - by)) < 2.6
    end
    return true
end
-- Nobody vanishes before the player's eyes: who is no longer needed walks away and is taken out later.
local function let_go(h)
    local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    if not ok or type(x) ~= "number" or not in_sight(x, y) then
        return send_home(h)
    end
    call("TASK::CLEAR_PED_TASKS", "h,b,b->", h, true, true)
    call("TASK::TASK_WANDER_STANDARD", "h,f32,i32->", h, 10.0, 0)
    crew.out[#crew.out + 1] = { h = h, clock = 0 }
end
-- Whether somebody can walk there: past the counter and the sofa, through the door, or in the street before it.
local function walkable(x, y)
    if y < -0.3 then
        return math.abs(x - ROOM.door) < 5 and y > -3
    elseif y < 0.5 then
        return math.abs(x - ROOM.door) < ROOM.half
    end
    local w = ROOM.walk
    return x > w[1] and x < (y > 1.5 and w[3] or w[2]) and y < w[4]
end
local function free_place(not_this, seat_only)
    local px, py = 99, 99
    local me = where()
    if me ~= nil then
        px, py = in_shop(me.x, me.y)
    end
    local free, seats = {}, {}
    for i in ipairs(PLACES_IN) do
        local taken = i == not_this or math.sqrt((PLACES_IN[i][1] - px) ^ 2 + (PLACES_IN[i][2] - py) ^ 2) < 1
        for _, o in ipairs(crew.list) do
            taken = taken or o.place == i
        end
        taken = taken or mate.now ~= nil and mate.now.place == i
        if not taken then
            free[#free + 1] = i
            if PLACES_IN[i].seat ~= nil then
                seats[#seats + 1] = i
            end
        end
    end
    if #seats > 0 then
        return seats[math.random(1, #seats)] -- nobody stands while there is a seat
    end
    if seat_only then
        return nil
    end
    return free[math.random(1, math.max(1, #free))]
end
local function arrive(s, p, seconds)
    s.goal, s.left = p, p.seat ~= nil and seconds + 30 or math.min(seconds, 20)
    s.act = p[4][math.random(1, #p[4])]
end
-- Someone else comes in from the street after a while.
local function newcomer(s, pause)
    s.name = LOOKS[math.random(1, #LOOKS)]
    s.model = vise.mm3_64(s.name)
    s.h, s.asked, s.seen, s.given_up, s.tries, s.clock, s.pause = nil, nil, true, nil, 0, 0, pause
    local from = STREET[math.random(1, #STREET)]
    spot(s, from[1], from[2], 180)
    s.leaving, s.sat, s.no_seat, s.busy, s.exit, s.pending, s.turning, s.frozen = nil, nil, nil, nil, nil, nil, nil, nil
    s.place = free_place(s.place) or s.place or 1
    local p = PLACES_IN[s.place]
    s.legs = { { FRONT[1], FRONT[2], street = true }, INSIDE, { p[1], p[2], p[3] } }
    arrive(s, p, math.random(30, 70))
    s.coming = true
end
-- The player goes first: customers stop in front of them, walk around them, and make room when they come close.
-- True when that is all to be done for now.
local function give_way(s)
    local me = where()
    local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
    if me == nil or not ok or type(x) ~= "number" or talk.mode ~= 0 then
        return false
    end
    local mx, my = in_shop(me.x, me.y)
    local px, py = in_shop(x, y)
    local ax, ay = mx - px, my - py
    if s.legs == nil then
        if math.sqrt(ax * ax + ay * ay) > 0.75 or s.goal == SMOKE or s.sat ~= nil then
            s.crowd = 0
            return false
        end
        s.crowd = (s.crowd or 0) + 0.25
        if s.crowd < 0.5 then
            return false
        end
        s.crowd = 0
        local i = free_place(s.place, s.mate)
        if i == nil then
            return false
        end
        s.place = i
        local p = PLACES_IN[i]
        s.legs, s.under_way = { { p[1], p[2], p[3] } }, false
        arrive(s, p, math.random(20, 50))
        return false
    end
    if not s.under_way or s.leg == nil then
        return false
    end
    local gx, gy = s.leg[1] - px, s.leg[2] - py
    local far_off = math.sqrt(gx * gx + gy * gy)
    if far_off < 0.2 then
        return false
    end
    gx, gy = gx / far_off, gy / far_off
    local along, across = ax * gx + ay * gy, ax * gy - ay * gx
    if along <= 0 or along > math.min(1.6, far_off + 0.6) or math.abs(across) > 0.62 then
        if s.held ~= nil then
            table.insert(s.legs, 1, s.leg) -- the way is free again
            next_leg(s)
        end
        return false
    end
    if s.held == nil then
        s.held = 0
        call("TASK::CLEAR_PED_TASKS", "h,b,b->", s.h, true, true)
    end
    s.held, s.clock = s.held + 0.25, 0
    if s.held < 1 then
        return true
    end
    if #s.legs == 0 and s.place ~= nil and along > far_off - 0.8 then
        -- the player stands where this one wants to go
        local i = free_place(s.place, s.mate)
        if i ~= nil then
            s.place = i
            local p = PLACES_IN[i]
            s.legs = { { p[1], p[2], p[3] } }
            arrive(s, p, math.random(20, 50))
            next_leg(s)
        end
        if i ~= nil or not s.mate then
            return true
        end -- the other character has no other seat: around the player
    end
    local first = across > 0 and -1 or 1 -- the side this one is on already
    for _, side in ipairs({ first, -first }) do
        for _, wide in ipairs({ 1.1, 0.9, 0.75 }) do
            local qx, qy = mx + gy * wide * side, my - gx * wide * side
            if walkable(qx, qy) then
                table.insert(s.legs, 1, s.leg)
                table.insert(s.legs, 1, { qx, qy })
                next_leg(s)
                return true
            end
        end
    end
    return true
end
local function decide(s)
    local dice = math.random()
    local smoking = false
    for _, o in ipairs(crew.list) do
        smoking = smoking or o.goal == SMOKE
    end
    if s.goal == SMOKE then
        -- back in, or away
        if dice < 0.6 then
            s.place = free_place(nil)
            local p = PLACES_IN[s.place or 1]
            s.legs = { FRONT, INSIDE, { p[1], p[2], p[3] } }
            return arrive(s, p, math.random(30, 70))
        end
        s.legs, s.leaving = { FRONT }, true
    elseif dice < 0.4 and not smoking then
        s.place = nil
        s.legs = { INSIDE, FRONT, { SMOKE[1], SMOKE[2], SMOKE[3] } }
        arrive(s, SMOKE, math.random(25, 45))
    elseif dice < 0.7 then
        -- nobody changes seats past the knees of the other character
        local i = mate.now == nil and free_place(s.place) or nil
        if i ~= nil then
            s.place = i
            local p = PLACES_IN[i]
            s.legs = { { p[1], p[2], p[3] } }
            return arrive(s, p, math.random(20, 50))
        end
        s.left = 15
    else
        s.legs, s.leaving = { INSIDE, FRONT }, true
    end
end
local function show_out(s)
    local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
    local inside = false
    if ok and type(x) == "number" then
        local _, deep = in_shop(x, y)
        inside = deep > -0.3
    end
    s.legs = inside and { INSIDE, FRONT } or { FRONT }
    s.leaving, s.under_way, s.held, s.coming = true, false, nil, nil
end
local function stroll(s)
    if talk.mode ~= 0 and not s.leaving and not s.mate then
        show_out(s) -- the shop is the player's own while they are being tattooed
    end
    if s.turning ~= nil then
        s.turning = s.turning - 0.25
        local ok, h = call("ENTITY::GET_ENTITY_HEADING", "h->f32", s.h)
        local off = ok and type(h) == "number" and math.abs(math.atan2(math.sin(h - s.head), math.cos(h - s.head))) or 9
        if s.turning <= 0 or s.turning < 3.5 and off < 0.2 then
            s.turning = nil
            act(s)
        end
        return
    end
    if give_way(s) then
        return
    end
    if s.legs ~= nil then
        local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
        local d = ok and type(x) == "number" and math.sqrt((x - s.x) ^ 2 + (y - s.y) ^ 2) or 0
        if not s.under_way and not rise(s) then
            s.clock = 0
            return
        end
        if s.clock > 0.5 and d < (#s.legs > 0 and 0.6 or 0.2) or not s.under_way then
            s.under_way = next_leg(s)
        elseif s.clock > (s.leg and s.leg.street and 40 or 17) then -- the way along the street is long
            if d > 1 and s.mate then
                mate.fails = mate.fails + 1
                mate.off = mate.fails >= 3
                return mate.leave_alone(string.format("yolda kaldi %.1f m", d))
            elseif d > 1 then
                vise.log(string.format("[nosee_ink_studio] kisi yolda kaldi %s %.1f m", s.name, d))
                let_go(s.h)
                return newcomer(s, 10)
            end
            s.under_way = next_leg(s)
        end
        if s.under_way then
            return
        end
        s.legs, s.coming = nil, nil
        if s.going then
            return mate.leave_alone("disarida")
        end
        if s.leaving then
            s.leaving = nil
            call("TASK::CLEAR_PED_TASKS", "h,b,b->", s.h, true, true)
            call("TASK::TASK_WANDER_STANDARD", "h,f32,i32->", s.h, 10.0, 0)
            crew.out[#crew.out + 1] = { h = s.h, clock = 0 }
            vise.log("[nosee_ink_studio] musteri gitti " .. s.name)
            return newcomer(s, math.random(30, 150)) -- the shop may well be empty for a while
        end
        s.clock, s.rest = 0, 5
        -- They turn first, with the back to the sofa; the scenario alone turned them round in one frame.
        call("TASK::TASK_ACHIEVE_HEADING", "h,f32,i32->", s.h, s.head, 4000)
        s.turning = 4
        return
    end
    if s.mate then
        return -- waits there for the player
    end
    s.left = s.left - 0.25
    if s.left <= 0 and s.sat ~= nil then
        local me = where()
        if me ~= nil then
            local px, py = in_shop(me.x, me.y)
            if math.sqrt((px - s.sat[1]) ^ 2 + (py - s.sat[2]) ^ 2) < 1.1 then
                s.left = 2 -- stays seated while the player stands in front
            end
        end
    end
    if s.left <= 0 and talk.mode == 0 and guide_post() ~= nil then
        decide(s)
        s.under_way = false
    end
end
-- Those who left are taken out of the world once they are far away.
local function see_off(me)
    for i = #crew.out, 1, -1 do
        local o = crew.out[i]
        o.clock = o.clock + 0.25
        local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", o.h, true)
        local there, exists = call("ENTITY::DOES_ENTITY_EXIST", "h->b", o.h)
        if there and exists == false then
            table.remove(crew.out, i)
        elseif upset(o.h) then -- nobody who can not be hurt fights in the street
            vise.log("[nosee_ink_studio] kavga eden musteri gonderildi")
            send_home(o.h)
            table.remove(crew.out, i)
        elseif not ok or type(x) ~= "number" or (o.clock > 90 or math.sqrt((x - me.x) ^ 2 + (y - me.y) ^ 2) > 35) and not in_sight(x, y) then
            send_home(o.h)
            table.remove(crew.out, i)
        end
    end
end
-- Customers appear at the first place in the street that is out of sight; without one they wait.
local function hidden_start(s)
    local me = where()
    if me == nil then
        return false
    end
    local off = math.sqrt((me.x - s.x) ^ 2 + (me.y - s.y) ^ 2)
    if s.coming then
        if off > 60 then
            return false -- the street has no ground yet
        end
        local first = math.random(1, 2)
        for i = 0, #STREET - 1 do
            local from = STREET[(first - 1 + i) % #STREET + 1]
            spot(s, from[1], from[2], 180)
            if not in_sight(s.x, s.y) then
                return true
            end
        end
        return false
    end
    -- Those who are in the shop from the start: from this far nobody makes them out behind the glass. A game loaded inside
    -- the shop begins with them.
    -- The artist does not wait long for the player to look away: without them there is no tattoo.
    return off > 25 or crew.age < 5 or not in_sight(s.x, s.y) or s.left == nil and s.clock >= (s.pause or 0) + 3
end
function mate.partner()
    local ok, h = call("PLAYER::_GET_PARTNER_PED", "->h")
    if not ok or type(h) ~= "string" or not vise.native.handle_valid(h) then
        return nil
    end
    local ok2, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", h)
    local ok3, dead = call("ENTITY::IS_ENTITY_DEAD", "h->b", h)
    return ok2 and there == true and ok3 and dead ~= true and h or nil
end
-- Walks them on when the game's own following took over, and back to the seat; not for ever.
function mate.keep(s, x, y)
    if s.turning ~= nil or s.held ~= nil or s.pending then
        s.still = 0
        return
    end
    if s.legs ~= nil then
        if s.leg == nil or not s.under_way then
            return
        end
        local d = math.sqrt((x - s.x) ^ 2 + (y - s.y) ^ 2)
        if d < 0.6 or s.best_leg ~= s.leg or d < s.best - 0.2 then
            s.best_leg, s.best, s.still = s.leg, d, 0
            return
        end
        s.still = (s.still or 0) + 0.25
        if s.still >= 2.5 and s.again < 8 then
            s.again, s.still = s.again + 1, 0
            table.insert(s.legs, 1, s.leg)
            next_leg(s)
            s.best_leg = s.leg
        end
    elseif s.sat ~= nil and s.sit_check == nil then
        s.still = (s.still or 0) + 0.25
        if s.still < 2 then
            return
        end
        s.still = 0
        local ok, yes = call("PED::IS_PED_USING_SCENARIO_HASH", "h,u32->b", s.h, s.sit)
        if ok and yes ~= true then
            s.slips = s.slips + 1
            if s.slips > 4 then
                mate.off = true
                return mate.leave_alone("oturmuyor")
            end
            local p = PLACES_IN[s.place]
            s.sat, s.busy, s.legs, s.under_way = nil, nil, { { p[1], p[2], p[3] } }, false
        end
    end
end
vise.events.on("nosee_ink:partner", function(p) -- the player tattoos them: they are not to be walked about
    mate.busy = type(p) == "table" and p.on == true
    if mate.busy and mate.now ~= nil then
        mate.leave_alone("dovme yapiliyor")
        mate.now = nil
    end
end)
function mate.look(me)
    if mate.busy then
        return
    end
    local h = mate.partner()
    local s = mate.now
    if s ~= nil and s.h ~= h then
        local ok, mine = call("PLAYER::PLAYER_PED_ID", "->h")
        if ok and mine == s.h then
            mate.leave_alone("oyuncu artik o")
        end
        s, mate.now = nil, nil -- somebody else, or gone: nothing to say to them
    end
    local a = ANCHOR[crew.shop]
    local function inside(x, y, z, edge)
        local right, deep = in_shop(x, y)
        return deep > edge and deep < ROOM.deep + 0.5 and math.abs(right) < ROOM.side + 0.3 and math.abs(z - a[3] - 1) < 2
    end
    mate.inn = inside(me.x, me.y, me.z, mate.inn and -0.8 or 0.2)
    mate.stay = mate.inn and mate.stay + 0.25 or 0
    if not mate.inn then
        mate.off, mate.fails = false, 0
    end
    local ok, x, y, z = false, nil, nil, nil
    if h ~= nil then
        ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
    end
    if not ok or type(x) ~= "number" or type(z) ~= "number" then
        mate.with = false
        return
    end
    local reach = mate.with and 45 or 30
    mate.with = math.sqrt((x - a[1]) ^ 2 + (y - a[2]) ^ 2) < reach and math.sqrt((me.x - a[1]) ^ 2 + (me.y - a[2]) ^ 2) < reach
    local ok2, driving = call("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", h, false, false, false)
    local free = ok2 and driving ~= true and not upset(h)
    if not mate.with or not free then
        return mate.leave_alone(free and "uzakta" or "kavga ya da arac")
    end
    if s == nil then
        local there = inside(x, y, z, 0.2)
        if guide_post() == nil or mate.off or not mate.inn and not there or mate.inn and mate.stay < 1 then
            return
        end
        s = { mate = true, name = "yol arkadasi", h = h, x = x, y = y, z = a[3] + 1, head = 0, clock = 0, again = 0, slips = 0, under_way = false }
        if mate.inn then
            for _, o in ipairs(crew.list) do
                if o.leaving and o.h ~= nil then
                    local ok3, ox, oy = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", o.h, true)
                    if ok3 and type(ox) == "number" and select(2, in_shop(ox, oy)) > -0.6 and mate.stay < 15 then
                        return -- first the customer comes out of the door, unless something holds them up
                    end
                end
            end
            s.place = free_place(nil, true)
            if s.place == nil then
                return -- a seat gets free when the customer has gone
            end
            local p = PLACES_IN[s.place]
            s.legs = there and { { p[1], p[2], p[3] } } or { { FRONT[1], FRONT[2], street = true }, INSIDE, { p[1], p[2], p[3] } }
            arrive(s, p, 0)
        else
            s.going, s.legs = true, { INSIDE, FRONT }
        end
        mate.now = s
        vise.log("[nosee_ink_studio] yol arkadasi " .. (s.going and "cikiyor" or "geliyor, yer " .. s.place))
    elseif not mate.inn and not s.going then
        if not inside(x, y, z, -0.3) then
            return mate.leave_alone("disarida")
        end
        s.going, s.place, s.legs, s.under_way, s.turning, s.held, s.again = true, nil, { INSIDE, FRONT }, false, nil, nil, 0
    end
    s.clock = s.clock + 0.25
    vary(s)
    stroll(s)
    if mate.now == s then
        mate.keep(s, x, y)
    end
end
-- Nobody fights in the shop, whoever they are and wherever it began: people of the game who bring a fight in, or start one
-- here, let it go, walk out by the door and are the game's own again. crew.quiet: those on the way out.
function mate.stop(q)
    call("TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h,b,b->", q.h, true, true)
    befriend(q.h)
    q.legs, q.under_way, q.clock = { INSIDE, FRONT }, false, 0
end
function mate.release(q)
    if q.group ~= nil then
        call("PED::SET_PED_RELATIONSHIP_GROUP_HASH", "h,u32->", q.h, q.group)
    end
    call("PED::SET_PED_COMBAT_ATTRIBUTES", "h,i32,b->", q.h, 46, true)
    call("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "h,b->", q.h, false)
end
function mate.peace(me)
    local a = ANCHOR[crew.shop]
    local function place(h) -- right, into the shop, whether that is in the room
        local ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
        if not ok or type(x) ~= "number" or type(z) ~= "number" then
            return nil
        end
        local right, deep = in_shop(x, y)
        return right, deep, deep > -0.3 and deep < ROOM.deep + 0.5 and math.abs(right) < ROOM.side + 0.3 and math.abs(z - a[3] - 1) < 2
    end
    for i = #crew.quiet, 1, -1 do
        local q = crew.quiet[i]
        local ok, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", q.h)
        local ok2, dead = call("ENTITY::IS_ENTITY_DEAD", "h->b", q.h)
        local right, deep, inside = place(q.h)
        q.clock = q.clock + 0.25
        if ok and there == false or ok2 and dead == true or right == nil then
            table.remove(crew.quiet, i)
        elseif q.out ~= nil then -- in the street: kept calm until they are some steps away
            q.out = q.out + 0.25
            if inside then
                q.out = nil
                mate.stop(q)
            elseif upset(q.h) then
                mate.stop(q)
                q.out = 0
                call("TASK::TASK_WANDER_STANDARD", "h,f32,i32->", q.h, 10.0, 0)
            elseif q.out > 12 then
                mate.release(q)
                table.remove(crew.quiet, i)
            elseif q.out % 1 == 0 then
                befriend(q.h)
            end
        elseif upset(q.h) then
            mate.stop(q)
        elseif not inside and deep < -0.8 then
            q.out = 0
            call("TASK::CLEAR_PED_TASKS", "h,b,b->", q.h, true, true)
            call("TASK::TASK_WANDER_STANDARD", "h,f32,i32->", q.h, 10.0, 0)
        elseif not q.under_way or q.clock > 12 or math.sqrt((right - q.leg[1]) ^ 2 + (deep - q.leg[2]) ^ 2) < 0.6 then
            if #q.legs == 0 then
                q.legs = { INSIDE, FRONT } -- somebody stood in the way: once more
            end
            q.under_way = next_leg(q)
        end
    end
    local function look(x, y)
        local h = person_near(x, y, a[3] + 1.3, 1.2)
        if h == nil or not upset(h) then
            return
        end
        local ok, mine = call("PLAYER::PLAYER_PED_ID", "->h")
        local _, _, inside = place(h)
        if not ok or h == mine or h == mate.partner() or not inside then
            return
        end
        local ok2, group = call("PED::GET_PED_RELATIONSHIP_GROUP_HASH", "h->u32", h)
        local q = { h = h, z = a[3] + 1, group = ok2 and type(group) == "number" and group or nil }
        crew.quiet[#crew.quiet + 1] = q
        mate.stop(q)
        vise.log("[nosee_ink_studio] dukkanda kavga bitti, disari yuruyor")
    end
    if mate.inn then -- who fights the player stands close to them
        for k = 0, 3 do
            look(me.x + 1.1 * math.cos(k * math.pi / 2), me.y + 1.1 * math.sin(k * math.pi / 2))
        end
    end
    local c, n = math.cos(math.rad(a[4])), math.sin(math.rad(a[4]))
    local wide, long = math.floor(ROOM.side), math.floor(ROOM.deep)
    local across = 2 * wide + 1
    for _ = 1, 6 do
        crew.watch = ((crew.watch or -1) + 1) % (across * long)
        local right, deep = crew.watch % across - wide, crew.watch // across + 0.5
        look(a[1] + right * c - deep * n, a[2] + right * n + deep * c)
    end
    local h = mate.partner()
    if h ~= nil and upset(h) then -- theirs is only ended, they are not sent away
        local _, _, inside = place(h)
        if inside then
            call("TASK::CLEAR_PED_TASKS", "h,b,b->", h, false, false)
        end
    end
end
-- Two customers while the player is alone, one while both are there.
function mate.customers()
    local n, pick, going = 0, nil, 0
    for _, s in ipairs(crew.list) do
        if s.leaving and s.h ~= nil then
            going = going + 1
        elseif s.left ~= nil and (s.h ~= nil or s.asked) then
            n = n + 1
            if s.h ~= nil and (pick == nil or s.sat == nil and pick.sat ~= nil) then
                pick = s -- rather one who stands or smokes
            end
        end
    end
    if mate.with and n > 1 and pick ~= nil and talk.mode == 0 and guide_post() ~= nil then
        show_out(pick)
        pick.turning, pick.pending, pick.place = nil, nil, nil -- the seat is free for the other character
        vise.log("[nosee_ink_studio] iki kisi geldi, musteri cikiyor " .. pick.name)
    end
    return n + going -- the next one comes when the last one is out
end
-- Four looks a second. Someone who is gone, dead or pushed far away is replaced; after three failed tries they stay away.
local function staff(dt)
    local want = lit ~= nil and ANCHOR[lit] ~= nil and lit or nil
    if want ~= crew.shop then
        if want == nil then
            return clear_crew()
        end
        start_crew(want)
        -- None, one or two customers are there; the others may come later.
        local there = math.random(0, 2)
        for i, s in ipairs(crew.list) do
            if s.left ~= nil and i > 1 + there then
                newcomer(s, math.random(30, 150))
            end
        end
    end
    crew.look = crew.look - dt
    if crew.look > 0 then
        return
    end
    crew.look = 0.25
    crew.age = (crew.age or 0) + 0.25
    if want == nil then
        for i = #crew.late, 1, -1 do
            local s = crew.late[i]
            local h = find_person(s)
            if h then
                send_home(h)
            end
            s.wait = s.wait - 0.25
            if h or s.wait <= 0 then
                table.remove(crew.late, i)
            end
        end
        return
    end
    crew.late = {}
    local me = where()
    if me == nil then
        return
    end
    see_off(me)
    mate.look(me)
    mate.peace(me)
    send_strays_home()
    local guests = mate.customers()
    local here, open = 0, 0
    for _, s in ipairs(crew.list) do
        s.clock = s.clock + 0.25
        if s.h ~= nil then
            local ok, there = call("ENTITY::DOES_ENTITY_EXIST", "h->b", s.h)
            local ok2, dead = call("ENTITY::IS_ENTITY_DEAD", "h->b", s.h)
            local ok3, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
            local gone = ok and there == false
            if gone or ok2 and dead == true or s.legs == nil and ok3 and type(x) == "number" and math.sqrt((x - s.x) ^ 2 + (y - s.y) ^ 2) > 2 then
                if not gone then
                    let_go(s.h)
                end
                vise.log("[nosee_ink_studio] kisi yenileniyor " .. s.name)
                s.h, s.clock, s.pause = nil, 0, 1.5
                if s.left ~= nil then
                    newcomer(s, 5)
                end
            else
                here = here + 1
                -- far away the floor may not be loaded: they are held until the player is nearer
                local off = ok3 and type(x) == "number" and math.sqrt((x - me.x) ^ 2 + (y - me.y) ^ 2) or 0
                if s.legs == nil and (s.frozen == true) ~= (off > (s.frozen and 55 or 65)) then
                    s.frozen = not s.frozen
                    call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", s.h, s.frozen)
                end
                s.rest = (s.rest or 0) - 0.25
                if s.rest <= 0 and s.legs == nil and upset(s.h) then
                    vise.log("[nosee_ink_studio] kisi sakinlesti " .. s.name)
                    calm(s)
                elseif s.legs ~= nil and upset(s.h) then -- on the way: the fight ends and they walk on
                    vise.log("[nosee_ink_studio] yoldaki sakinlesti " .. s.name)
                    call("TASK::CLEAR_PED_TASKS_IMMEDIATELY", "h,b,b->", s.h, true, true)
                    befriend(s.h)
                    if s.under_way and s.leg ~= nil then
                        table.insert(s.legs, 1, s.leg)
                    end
                    s.under_way, s.held, s.busy, s.exit = false, nil, nil, nil
                elseif not (ok3 and on_the_floor(s, z)) and s.clock % 2 == 0 then
                    befriend(s.h)
                    if not s.unseen then
                        call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", s.h, true) -- nobody stays unseen
                    end
                end
                vary(s)
                if s.left ~= nil and not s.frozen then
                    stroll(s)
                end
            end
        elseif mate.with and s.left ~= nil and not s.asked and guests >= 1 then
            s.held_back, s.place = true, nil -- nobody new comes, and no seat is kept for them
        elseif s.held_back then
            s.held_back = nil
            newcomer(s, math.random(20, 60))
        elseif s.given_up and s.left == nil then -- without the artist there is no tattoo: tried again, for as long as it takes
            local h = find_person(s)
            if h then
                s.given_up = nil -- came after all
                settle(s, h)
            elseif s.clock >= 5 then
                stand_in(s)
                s.given_up, s.tries, s.clock = nil, 0, 0
            end
        elseif not s.given_up then
            open = open + 1
            if s.left ~= nil and talk.mode ~= 0 and not s.asked then
                s.clock = 0 -- new customers come after the tattoo
            end
            local h = (s.asked or not s.seen or s.tries > 0) and find_person(s) or nil -- tries: the one asked for before may come late
            s.seen = true
            if not h and not s.asked and s.left ~= nil and not s.coming and crew.age >= 5 and math.sqrt((me.x - s.x) ^ 2 + (me.y - s.y) ^ 2) < 25 then
                newcomer(s, 5) -- too late to be there already: comes in from the street
            end
            if h then
                settle(s, h)
            elseif s.asked then
                if s.clock > 12 then
                    crew.lost[#crew.lost + 1] = { name = s.name, model = s.model, x = s.x, y = s.y, z = s.z, wait = 60 }
                    s.asked, s.given_up, s.clock = nil, s.tries >= 3, s.tries >= 3 and 0 or s.clock
                end
            elseif s.clock >= (s.pause or 0) and math.sqrt((me.x - s.x) ^ 2 + (me.y - s.y) ^ 2) > 1.2 and hidden_start(s) then
                call("STREAMING::REQUEST_MODEL", "u64->", s.model)
                local ok, loaded = call("STREAMING::HAS_MODEL_LOADED", "u64->b", s.model)
                s.vain = (s.vain or 0) + 0.25
                if s.left == nil and s.vain > 20 then -- the model does not load, or the game refuses
                    s.given_up, s.clock, s.vain = true, 0, 0
                elseif ok and loaded == true then
                    pace.last = "kisi " .. tostring(s.name or s.model)
                    local ok2, queued = call("VISE::_CREATE_PED", "u64,v3,f32->i32", s.model, s.x, s.y, s.z, s.head)
                    if ok2 and queued ~= 0 then
                        s.asked, s.tries, s.clock, s.vain = true, s.tries + 1, 0, 0
                        guests = guests + (s.left ~= nil and 1 or 0)
                    elseif not ok2 then
                        s.given_up, s.clock = true, 0
                        vise.log("[nosee_ink_studio] kisi istenemedi " .. tostring(s.name) .. ": " .. tostring(queued))
                    end
                end
            end
        end
    end
    if open == 0 and not crew.told then
        crew.told = true
        vise.log(string.format("[nosee_ink_studio] kisiler K%d gelen=%d gelmeyen=%d", want, here, #crew.list - here))
    end
end
-- Focusing the artist or anybody else in the shop (right mouse button, LT, L2) adds the row "Get tattooed" to the game's own list beside "Greet".
-- The game picks its button: A, Cross, or Shift on the keyboard.
local FOCUSING = "0xF8F71B7DE5AE4019" -- PLAYER::_IS_PLAYER_FREE_FOCUSING, not known by its name
local TAKE = { 0x37933367, 0xC7B5340A } -- SCRIPT_RDOWN, FRONTEND_ACCEPT: the game's own word for A
local function focusing(id)
    local ok, yes = call(FOCUSING, "i32->b", id)
    return ok and yes == true
end
local function taking()
    for _, c in ipairs(TAKE) do
        local ok, yes = call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", 0, c)
        if ok and yes == true then
            return true
        end
    end
    return false
end
local function offer(id)
    local s = crew.list[1]
    if talk.mode ~= 0 or s == nil or s.h == nil or s.left ~= nil or not focusing(id) then
        return false
    end
    -- The game picks who is focused, and that is often a customer who stands closer than the artist behind the counter.
    local out = buffer.create(16)
    local ok, yes = call("PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY", "i32,buf,b,b->b", id, out, true, true)
    if not ok or yes ~= true then
        return false
    end
    local who = buffer.readstring(out, 0, 16)
    for _, o in ipairs(crew.list) do
        if o.h == who then
            return true
        end
    end
    return false
end
-- Some players see the row grey and pressing it does nothing. So the same keys are also read here: near the artist, with
-- the focus button held, Shift / A / Cross held for a moment. Only while the player looks at the artist: these keys mean
-- other things everywhere else.
function talk.at_artist(s, id)
    local out = buffer.create(16)
    local ok, yes = call("PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY", "i32,buf,b,b->b", id, out, true, true)
    if ok and yes == true then
        return buffer.readstring(out, 0, 16) == s.h -- the game says who is focused
    end
    local ok2, cx, cy = call("CAMERA::GET_GAMEPLAY_CAM_COORD", "->v3")
    local ok3, _, _, yaw = call("CAMERA::GET_GAMEPLAY_CAM_ROT", "i32->v3", 2)
    if not ok2 or not ok3 or type(cx) ~= "number" or type(yaw) ~= "number" then
        return false
    end
    local dx, dy = s.x - cx, s.y - cy
    local ahead, beside = -math.sin(yaw) * dx + math.cos(yaw) * dy, math.cos(yaw) * dx + math.sin(yaw) * dy
    return ahead > 0.3 and math.abs(beside) < 0.7 -- metres the look goes past them
end
function talk.by_hand(dt, id)
    local function any(name, keys)
        for _, k in ipairs(keys) do
            local ok, yes = pcall(function() return vise.input[name](k) end)
            if ok and yes == true then
                return true
            end
        end
        return false
    end
    local function game(...) -- a controller VISE does not see is still seen by the game
        for _, c in ipairs({ ... }) do
            local ok, yes = call("PAD::IS_CONTROL_PRESSED", "i32,u32->b", 0, c)
            if ok and yes == true then
                return true
            end
        end
        return false
    end
    local s, me = crew.list[1], nil
    if talk.mode == 0 and s ~= nil and s.h ~= nil and s.left == nil then
        me = where()
    end
    local _, pull = pcall(function() return vise.input.pad_axis("LT") end) -- the trigger is an axis
    local aim = me ~= nil and math.sqrt((me.x - s.x) ^ 2 + (me.y - s.y) ^ 2) < 2.8 and math.abs(me.z - s.z) < 1.5
        and (any("is_down", { "RMB" }) or type(pull) == "number" and pull > 0.3 or game(0x2B314A1E, 0x51104035)) -- SCRIPT_LT, FRONTEND_LT
        and talk.at_artist(s, id)
    local press = aim and (any("is_down", { "LSHIFT", "RSHIFT" }) or any("pad_is_down", { "A" }) or game(0x37933367)) -- SCRIPT_RDOWN
    if not aim then
        talk.ready = false
    elseif not press then
        talk.ready = true -- a key that was down before does not count
    end
    talk.hand = press and talk.ready and (talk.hand or 0) + dt or 0
    return talk.hand > 0.4
end
local function close_row()
    if talk.row ~= nil then
        pcall(vise.gameui.group_close, talk.row)
        talk.row = nil
    end
end
-- The body as SPOT says. The game turns its player back by itself, so it is said for a while.
local function face_door()
    local a = ANCHOR[crew.shop]
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if a ~= nil and ok then
        local h = math.rad(a[4] + SPOT[3])
        h = math.atan2(math.sin(h), math.cos(h))
        call("PED::SET_PED_DESIRED_HEADING", "h,f32->", ped, h)
        call("ENTITY::SET_ENTITY_HEADING", "h,f32->", ped, h)
    end
end
local function begin(shop) -- shop: started at the counter of that one, nosee_ink.luau does the rest
    local a, to = ANCHOR[shop or crew.shop], shop ~= nil and PLAN[shop][9] or SPOT
    local turn = math.rad(a[4])
    local c, n = math.cos(turn), math.sin(turn)
    local there = put(a[1] + to[1] * c - to[2] * n, a[2] + to[1] * n + to[2] * c, a[3] + 1)
    if there then
        local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
        if ok then
            call("TASK::CLEAR_PED_TASKS", "h,b,b->", ped, true, true)
        end
        talk.turn = 1.5
        face_door()
    end
    vise.log("[nosee_ink_studio] dovme basliyor, yerinde " .. tostring(there == true))
    if shop == nil then
        vise.events.emit("nosee:set", { page = "nosee_ink", item = "yap" })
    end
end
vise.events.on("nosee_ink:begin", function(p) -- the key at the counter
    local shop = type(p) == "table" and tonumber(p.shop) or nil
    if shop ~= nil and ANCHOR[shop] ~= nil and talk.mode == 0 and not talk.off then
        close_row()
        talk.start = nil
        begin(shop)
    end
end)
local function conversation(dt)
    if crew.shop == nil then
        talk.start, talk.turn = nil, nil
        return close_row()
    end
    if talk.turn ~= nil then
        talk.turn = talk.turn - dt
        face_door()
        if talk.turn <= 0 then
            talk.turn = nil
        end
    end
    local ok, id = call("PLAYER::GET_PLAYER_INDEX", "->i32")
    id = ok and type(id) == "number" and id or 0
    if talk.start ~= nil then
        -- the keys are let go first: Nosee Ink uses them as well
        talk.start = talk.start - dt
        if talk.start <= 0 or not (taking() or focusing(id)) then
            talk.start = nil
            begin()
        end
        return
    end
    if talk.by_hand(dt, id) then -- the row had its chance: it answers at once when it works
        vise.log("[nosee_ink_studio] satir yanit vermedi, tusla basladi; satir " .. tostring(talk.row ~= nil))
        close_row()
        talk.hand, talk.ready, talk.start = 0, false, 2
        return
    end
    if not offer(id) then
        return close_row()
    end
    if talk.row == nil then
        local ok2, row = pcall(vise.gameui.group, "", { "Get tattooed" })
        talk.row = ok2 and type(row) == "number" and row or nil
        return
    end
    local ok3, pressed, why = pcall(vise.gameui.group_poll, talk.row)
    if ok3 and pressed == 1 then
        talk.row, talk.start = nil, 2 -- the row is gone once it was pressed
    elseif why == "not_found" then
        talk.row = nil
    end
end

-- While tattooing, whatever stands between the camera and the player is not drawn.
local function show(s, on)
    if s.h ~= nil and (s.unseen == true) == on then
        s.unseen = not on
        call("ENTITY::SET_ENTITY_VISIBLE", "h,b->", s.h, on)
    end
end
local function clear_view(dt)
    talk.look = talk.look - dt
    if talk.look > 0 then
        return
    end
    talk.look = 0.1
    local v = talk.mode ~= 0 and talk.cam or nil
    local me = v ~= nil and where() or nil
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local ok2, h = false, nil
    if me ~= nil and ok then
        ok2, h = call("ENTITY::GET_ENTITY_HEADING", "h->f32", ped)
    end
    if not ok2 or type(h) ~= "number" then
        me = nil
    end
    local cx, cy = 0, 0
    if me ~= nil then
        -- the camera's place comes in the player's own space
        cx, cy = v.px * math.cos(h) - v.py * math.sin(h), v.px * math.sin(h) + v.py * math.cos(h)
    end
    local l = math.sqrt(cx * cx + cy * cy)
    local function between(s)
        if me == nil or l < 0.3 then
            return false
        end
        local x, y = s.x - me.x, s.y - me.y
        local along = (x * cx + y * cy) / l -- metres from the player towards the camera
        return along > 0.45 and along < l + 0.9 and math.abs(x * cy - y * cx) / l < 0.8
    end
    for _, s in ipairs(decor.items) do
        local flat = s.name == "mint_rug_14a" or s.name == "mint_mat_entrance_05a"
        show(s, flat or s.high > 2.3 or not between(s))
    end
    if crew.list[1] ~= nil then
        show(crew.list[1], not between(crew.list[1]))
    end
end

-- An automatic door: its two halves slide behind the windows for everybody who comes near, and back again.
-- metres to the right when open. The door of the second studio turns instead, away from the one who comes, like a door that is pushed.
local DOORS = { prop_am_door_com_06a_l = -0.96, prop_am_door_com_06a_r = 0.96, prop_am_door_com_01a_r = "turns" }
local door = { open = 0, wide = false, look = 0, side = 1 } -- side 1: turns into the shop
-- Where a door belongs that stands open that far: x, y, heading
local function door_place(s, open)
    local ease = open * open * (3 - 2 * open) -- starts and stops softly
    local way = DOORS[s.name]
    if way == "turns" then
        local head = s.head + door.side * ease * math.rad(88)
        return s.x, s.y, math.atan2(math.sin(head), math.cos(head))
    end
    local back = ROOM.back * math.min(1, open * 8) -- first a little into the shop, so that they pass behind the windows
    return s.x + math.cos(s.head) * way * ease - math.sin(s.head) * back, s.y + math.sin(s.head) * way * ease + math.cos(s.head) * back, s.head
end
local function no_doors(why)
    for _, s in ipairs(decor.items) do
        if DOORS[s.name] ~= nil and s.h ~= nil then
            drop_piece(s.h)
            decor.held[s.h] = nil
            s.h, s.given_up = nil, true -- a new one the next time the shop is furnished
        end
    end
    vise.log("[nosee_ink_studio] kapi kaldirildi: " .. why)
end
-- Nobody may ever stand before a door that does not open, whatever went wrong. So the game is asked, not our own notes: while
-- the door should stand open, does it? Is there a second one, or the game's own? If it cannot be moved it goes, and a player who
-- still walks against something in the open doorway is set down behind it.
local guard = { look = 0, push = 0 }
local function walks() -- the player holds a direction
    for _, k in ipairs({ "W", "A", "S", "D", "UP", "DOWN", "LEFT", "RIGHT" }) do
        local ok, v = pcall(vise.input.is_down, k)
        if ok and v == true then
            return true
        end
    end
    for _, k in ipairs({ "LX", "LY" }) do
        local ok, v = pcall(function() return vise.input.pad_axis(k) end)
        if ok and type(v) == "number" and math.abs(v) > 0.4 then
            return true
        end
    end
    return false
end
local function guard_door(dt)
    if not door.wide or door.open < 1 then
        guard.look, guard.push, guard.x = 0.5, 0, nil
        return
    end
    guard.look = guard.look - dt
    if guard.look > 0 then
        return
    end
    guard.look = 0.5
    for _, s in ipairs(decor.items) do
        if DOORS[s.name] ~= nil then
            for _, mission in ipairs({ true, false }) do
                local ok, h = call("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", "v3,f32,u64,u64,b->h", s.x, s.y, s.z, 0.3, s.model, 0, mission)
                if ok and type(h) == "string" and vise.native.handle_valid(h) and h ~= s.h and not s.asked then
                    drop_piece(h)
                    vise.log("[nosee_ink_studio] ikinci kapi kaldirildi " .. s.name)
                end
            end
        end
        if DOORS[s.name] ~= nil and s.h ~= nil then
            local x, y, head = door_place(s, 1)
            local ok, rx, ry = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
            local ok2, turned = call("ENTITY::GET_ENTITY_HEADING", "h->f32", s.h)
            local off = ok and type(rx) == "number" and type(ry) == "number" and math.sqrt((rx - x) ^ 2 + (ry - y) ^ 2) or 0
            if ok2 and type(turned) == "number" then
                off = math.max(off, 1 - math.cos(turned - head))
            end
            s.bad = off > 0.15 and (s.bad or 0) + 1 or 0
            if s.bad >= 4 then
                no_doors("acilmiyor")
                break
            elseif s.bad > 0 then
                s.swung = nil -- once more
            else
                call("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", s.h, false, false, false)
            end
        end
    end
    -- Walking against the open doorway and getting nowhere?
    local a, me = ANCHOR[decor.shop], where()
    local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    local ok2, h = false, nil
    if ok then
        ok2, h = call("ENTITY::GET_ENTITY_HEADING", "h->f32", ped)
    end
    if me == nil or not ok2 or type(h) ~= "number" then
        return
    end
    local c, n = math.cos(math.rad(a[4])), math.sin(math.rad(a[4]))
    local side, deep = (me.x - a[1]) * c + (me.y - a[2]) * n - ROOM.door, -(me.x - a[1]) * n + (me.y - a[2]) * c
    local ahead = math.sin(h) * n + math.cos(h) * c -- 1: faces into the shop, -1: out of it
    local moved = guard.x ~= nil and math.sqrt((me.x - guard.x) ^ 2 + (me.y - guard.y) ^ 2) or 9
    guard.x, guard.y = me.x, me.y
    if talk.mode ~= 0 or math.abs(side) > 0.7 or math.abs(deep) > 1 or ahead * deep > -0.0001 or math.abs(ahead) < 0.6 or moved > 0.12 or not walks() then
        guard.push = 0
        return
    end
    guard.push = guard.push + 0.5
    if guard.push == 2 then
        no_doors("oyuncu gecemiyor")
    elseif guard.push >= 3.5 then
        local to = deep < 0 and 1.3 or -1.3
        put(a[1] + ROOM.door * c - to * n, a[2] + ROOM.door * n + to * c, me.z)
        guard.push, guard.x = 0, nil
        vise.log("[nosee_ink_studio] oyuncu kapidan gecirildi")
    end
end
local function swing(dt)
    if decor.shop == nil then
        door.open, door.wide, door.side = 0, false, 1
        return
    end
    door.look = door.look - dt
    if door.look <= 0 then
        door.look = 0.1
        local a = ANCHOR[decor.shop]
        door.wide = false
        local dx, dy = a[1] + ROOM.door * math.cos(math.rad(a[4])), a[2] + ROOM.door * math.sin(math.rad(a[4]))
        local function near(x, y)
            if math.sqrt((x - dx) ^ 2 + (y - dy) ^ 2) >= (ROOM.reach or 2.1) then
                return false
            end
            if door.open == 0 and not door.wide then
                local deep = (y - a[2]) * math.cos(math.rad(a[4])) - (x - a[1]) * math.sin(math.rad(a[4]))
                door.side = deep < 0 and 1 or -1
            end
            return true
        end
        local me = where()
        if me ~= nil then
            door.wide = near(me.x, me.y)
        end
        local function look(h, stays)
            local ok, x, y = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
            if ok and type(x) == "number" and near(x, y) then
                local _, deep = in_shop(x, y)
                door.wide = door.wide or not stays or deep < 0.7
            end
        end
        local function passer(s)
            if s.h ~= nil and s.legs ~= nil then
                -- only for those who go through it, not for those who walk past it inside
                local out = s.leg ~= nil and s.leg[2] < 0
                for _, leg in ipairs(s.legs) do
                    out = out or leg[2] < 0
                end
                look(s.h, not out)
            end
        end
        for _, s in ipairs(crew.list) do
            passer(s)
        end
        if mate.now ~= nil then
            passer(mate.now)
        end
        for _, o in ipairs(crew.out) do
            look(o.h)
        end
    end
    local to = door.wide and 1 or 0
    door.open = to == door.open and to or to > door.open and math.min(1, door.open + dt * (ROOM.reach and 2.4 or 1.6)) or math.max(0, door.open - dt)
    for _, s in ipairs(decor.items) do
        -- Each half knows how far it stands open: one that is made while somebody is already in the doorway starts closed.
        local way = s.h ~= nil and (s.swung or 0) ~= door.open and DOORS[s.name] or nil
        if way ~= nil then
            local x, y, head = door_place(s, door.open)
            local z = s.z
            if way ~= "turns" then
                local ok, _, _, now = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", s.h, true)
                z = ok and type(now) == "number" and now or s.z
            end
            call("ENTITY::_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET", "h,v3,f32,b,b,f32->", s.h, x, y, z, head, false, false, 0)
        end
        if way ~= nil and s.h ~= nil then
            call("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", s.h, door.open == 0, door.open == 0, false)
            s.swung = door.open
        end
    end
    guard_door(dt)
end

-- The shop is no interior for the game: rain does not fall in it, but everybody in it gets wet. They dry instead.
local dry = { look = 0, was = {} }
local function keep_dry(dt)
    dry.look = dry.look - dt
    if dry.look > 0 then
        return
    end
    dry.look = 0.5
    local now = {}
    local function towel(h)
        local ok, x, y, z = call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", h, true)
        if not ok or type(x) ~= "number" or math.abs(z - ANCHOR[crew.shop][3] - 1) > 1.5 then
            return
        end
        local side, deep = in_shop(x, y)
        local ok2, wet = call("0x4C68AA237855126A", "h->f32", h) -- PED::_GET_PED_WETNESS_AMOUNT
        if math.abs(side) > ROOM.side or deep < 0 or deep > ROOM.deep or not ok2 or type(wet) ~= "number" then
            return
        end
        -- about twelve seconds from soaked to dry
        local want = math.max(0, math.min(wet, dry.was[h] or wet) - 0.04)
        now[h] = want
        if want <= 0.02 then
            if wet > 0 then
                call("PED::CLEAR_PED_WETNESS", "h->", h)
            end
        else
            call("0x8F175D3406300A44", "h,f32->", h, want) -- PED::_SET_PED_WETNESS_AMOUNT
        end
    end
    if crew.shop ~= nil then
        local ok, ped = call("PLAYER::PLAYER_PED_ID", "->h")
        if ok and ped ~= nil then
            towel(ped)
        end
        for _, s in ipairs(crew.list) do
            if s.h ~= nil then
                towel(s.h)
            end
        end
        if mate.now ~= nil then
            towel(mate.now.h)
        end
    end
    dry.was = now
end

-- The radio script keeps every radio at the player's own level for the car. In the shop it plays at full level; the
-- radio script sets its own level again within two seconds after that.
-- The radios themselves start at 0.39 of their loudness (read in the game) and are turned up as well.
local RADIOS = { prop_am_radio_01a = true, prop_am_stereo_01a = true }
-- They start with VCRR, once: AUDIO::_PUSH_ENTITY_RADIO_OVERRIDE with the values the game gives it by itself. A station the
-- player picks on the radio wheel counts for more than this one (seen in the game), so theirs stays.
local VCRR = 0xA7E557A1
local function tune(h)
    local b = buffer.create(256)
    buffer.writei32(b, 8, 4) -- weight
    buffer.writeu32(b, 12, VCRR)
    buffer.writei32(b, 36, -1)
    buffer.writei32(b, 40, -1)
    for _, flag in ipairs({ 44, 47, 48 }) do
        buffer.writeu8(b, flag, 1)
    end
    call("0x334FA1E99A0A0520", "h,buf->b", h, b)
end
local loud, louder = 0, 0
local function loud_radio(dt)
    louder = louder - dt
    if decor.shop ~= nil and louder <= 0 then
        louder = 2
        for _, s in ipairs(decor.items) do
            if RADIOS[s.name] and s.h ~= nil then
                -- A new radio forgets the order although it answers yes, so it is said until the station is really on.
                if not s.tuned then
                    local ok, now = call("0x383462BD52AD0E50", "h->u32", s.h) -- AUDIO::_GET_ENTITY_RADIO_STATION
                    s.tuned = ok and now == VCRR
                    if not s.tuned then
                        tune(s.h)
                    end
                end
                call("0x3ABE57D595F9AD3F", "h,f32,b->b", s.h, 4, true) -- AUDIO::_SET_ENTITY_RADIO_VOLUME
            end
        end
    end
    loud = loud - dt
    if decor.shop ~= nil and loud <= 0 then
        loud = 0.1
        vise.events.emit("bizim.radyo_ses", 100)
    end
end
vise.events.on("nosee_ink:cam", function(v)
    if type(v) == "table" and type(v.px) == "number" and type(v.py) == "number" then
        talk.cam = v
    end
end)
vise.events.on("nosee_ink:state", function(p)
    if type(p) == "table" then
        talk.mode = tonumber(p.mode) or 0
    end
end)
-- One part that fails must not stop the others: a fault in the lamps would leave the door shut.
local faults = {}
local function part(name, f, ...)
    local ok, why = pcall(f, ...)
    if not ok and (faults[name] or 0) < 3 then
        faults[name] = (faults[name] or 0) + 1
        vise.log("[nosee_ink_studio] hata " .. name .. ": " .. tostring(why))
    end
end
-- Without our own models the game's would stand there, as white blocks bigger than the house. Then nothing is touched, and
-- the tattoos are made at the door, see desk in nosee_ink.luau.
local off = false
vise.events.on("nosee_ink:stream", function(p)
    local why = type(p) == "table" and tonumber(p.why) or 0
    if why ~= 0 and not off then
        off, talk.off = true, true
        vise.log("[nosee_ink_studio] stream files missing (" .. why .. "), the studios stay closed")
        unhide()
        clear_decor()
        clear_signs()
        strip()
        clear_crew()
        lit, furnished = nil, false
    end
end)
vise.on_tick(function(dt)
    dt = type(dt) == "number" and dt or 0.016
    if off then
        part("on_map", on_map, dt)
        part("list_them", list_them, dt)
        return
    end
    if not opened and where() ~= nil then
        opened = true
        for _, p in ipairs(SHUT) do
            for _, d in ipairs(p[7]) do
                hide(d[1], d[2], d[3], d[4])
            end
        end
    end
    part("watch_frames", watch_frames, dt)
    part("dim_lamps", dim_lamps, dt, lit or signs.up)
    part("draw_lamps", draw_lamps, dt)
    part("watch_shut", watch_shut, dt)
    part("furnish", furnish, dt)
    part("hang", hang, dt)
    part("dress", dress, dt)
    part("on_map", on_map, dt)
    part("list_them", list_them, dt)
    part("sign_glow", sign_glow)
    part("staff", staff, dt)
    part("conversation", conversation, dt)
    part("clear_view", clear_view, dt)
    part("swing", swing, dt)
    part("loud_radio", loud_radio, dt)
    part("keep_dry", keep_dry, dt)
end)
if type(vise.on_unload) == "function" then
    pcall(vise.on_unload, function()
        unhide()
        close_row()
        clear_decor()
        clear_signs()
        strip()
        unpin()
        clear_crew()
    end)
end
vise.log("[nosee_ink_studio] 0.3.10.4 hazir")
