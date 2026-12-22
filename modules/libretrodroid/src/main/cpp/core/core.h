/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef LIBRETRODROID_CORE_H
#define LIBRETRODROID_CORE_H

#include <string>

#include "libretro.h"

namespace libretrodroid {

class Core {
public:
    void (*retro_init)(void) = nullptr;
    void (*retro_deinit)(void) = nullptr;
    unsigned (*retro_api_version)(void) = nullptr;
    void (*retro_cheat_reset)(void) = nullptr;
    void (*retro_cheat_set)(unsigned index, bool enabled, const char *code) = nullptr;
    void (*retro_get_system_info)(struct retro_system_info *info) = nullptr;
    void (*retro_get_system_av_info)(struct retro_system_av_info *info) = nullptr;
    void (*retro_set_controller_port_device)(unsigned port, unsigned device) = nullptr;
    void (*retro_reset)(void) = nullptr;
    void (*retro_run)(void) = nullptr;
    size_t (*retro_serialize_size)(void) = nullptr;
    bool (*retro_serialize)(void *data, size_t size) = nullptr;
    bool (*retro_unserialize)(const void *data, size_t size) = nullptr;
    size_t (*retro_get_memory_size)(unsigned id) = nullptr;
    void* (*retro_get_memory_data)(unsigned id) = nullptr;
    bool (*retro_load_game)(const struct retro_game_info *game) = nullptr;
    void (*retro_unload_game)(void) = nullptr;
    void (*retro_set_video_refresh)(retro_video_refresh_t) = nullptr;
    void (*retro_set_environment)(retro_environment_t) = nullptr;
    void (*retro_set_audio_sample)(retro_audio_sample_t) = nullptr;
    void (*retro_set_audio_sample_batch)(retro_audio_sample_batch_t) = nullptr;
    void (*retro_set_input_poll)(retro_input_poll_t) = nullptr;
    void (*retro_set_input_state)(retro_input_state_t) = nullptr;

    Core(const std::string& soCorePath);
    ~Core();

private:
    void open(const std::string& soCorePath);
    void close();

    void* libHandle = nullptr;
};

}



#endif //LIBRETRODROID_CORE_H
