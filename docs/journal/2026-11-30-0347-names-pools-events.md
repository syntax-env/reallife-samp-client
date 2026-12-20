# 2026-11-30: #2815, pool sizes in Renderer, the shadow setting, the event look-ats

## Done

- Names of our own (each marked `// name ours, not the original's (unconfirmed)`), as `#define`s whose expansion
  is the literal as written:
  - the pools' sizes in the headers that own the arrays, used in the declarations and in the loops over them:
    `Shadows.h` (`MAX_STORED_SHADOWS`, `MAX_STATIC_SHADOWS`, `MAX_PERMANENT_SHADOWS`, `MAX_POLY_BUNCHES`),
    `RealTimeShadow.h` (`MAX_REALTIME_SHADOWS`), `skidmarks.h` (`MAX_NUM_SKIDMARKS`, `MAX_SKIDMARK_POINTS`),
    `glass.h`, `fluff.h` (plane trail points, escalators), `specialfx.h` (bullet traces, motion blur streaks, 3D
    markers, user markers, direction arrows, checkpoints, light effects); `PostEffects.cpp`'s heat haze particles;
    `skidmarks.cpp`'s point interval.
  - `MobileSettings.h`: `MS_SHADOWS_OFF`/`LOW`/`HIGH` for `MS_Shadows`'s values, used in Shadows and
    RealTimeShadow (Core's and Peds' uses are left to their directories).
  - `Shadows.cpp`'s `RenderBuffer::StartStoring`: `Sprite.h`'s existing `TEMPBUFFERINDEXSIZE`/`TEMPBUFFERVERTSIZE`.
  - `Events.h`: `EVENT_LOOKAT_SPEED`/`BLEND_TIME`/`PRIORITY`, the `0.25f, 500, 3` every event response passes to
    `IKChainManager_c::LookAt` (Events.cpp and EventHandler.cpp); `Events.cpp`'s friendly-fire damage scale and cap.

## Learned

- The same `0.25f, 500, 3` look-at arguments recur in Task and Peds units; `IKChain.h` (Ragdoll) would be the
  shared home, perhaps as default arguments (unconfirmed: whether the original's calls left them out).
