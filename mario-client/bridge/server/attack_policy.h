// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "MarioTalents.h"
#include "mario_bridge.h"
#include <optional>
namespace MarioMotion {
// Pure server-side selection helper, not a packet handler. Never use a build supplied by a client.
// The returned spell must still pass native spell ownership, target, range, facing, LOS,
// movement authorization, alive/control state and cooldown/GCD checks. No triggered casts.
inline std::optional<uint32_t> ResolveMelee(Mario::Build const& serverBuild, unsigned level, uint32_t kind){
 if(level>80||!Mario::Valid(serverBuild,level))return {};
 uint32_t id;
 switch(kind){case MB_PUNCH:id=Mario::Punch+Mario::SpeedStage(serverBuild);break;case MB_KICK:id=Mario::Kick+Mario::SpeedStage(serverBuild);break;default:return {};}
 if(!Mario::Allowed(serverBuild,id))return {};
 return id;
}
}
