/* Hoshino Shield Probe (yui.hoshino-shield-probe): research for Hoshino's kit. The SH-20 Ballistic Shield wears the
 * Iron Horus: a unit of this mod's data (hellforge-data.json) with the SH-20's collision, its three bands on the
 * hinge joints (models/src/iron_horus_build.py) and a Z fold of its own on the SH-20's draw and holster events.
 * Every SH-20 in the session changes; turn it off when done.
 *
 * Watch: does the shield show, unfold when drawn, fold onto the back when put away, and stop bullets as the SH-20 does. */
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"

#define VERSION "0.1.1"
#define BUILD "25480438"
#define IRON_HORUS 0x52D7E3D6B05D45D3ull   /* "yui/hoshino_shield_probe/iron_horus" */

static const HfSet kShieldSet[] = {{HF_FIELD(Unit, unit), HF_U64(IRON_HORUS)}, {0}};
static const HfEditDef kShield = {sizeof kShield, .entity = HF_ENTITY_SH20_BALLISTIC_SHIELD_BACKPACK, .set = kShieldSet};

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    if (!api || api->version < 16 || !api->build_id() || strcmp(api->build_id(), BUILD)) return 1;
    api->log(mod, "Hoshino Shield Probe " VERSION ": the SH-20 Ballistic Shield wears the Iron Horus");
    if (api->edit_entity(mod, &kShield)) api->log(mod, "the SH-20's unit could not be changed (the log above says why)");
    return 0;
}
