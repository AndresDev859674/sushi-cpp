# `.sds` Lua runtime

Sushi scripts are **Lua 5.0**-style files. This module runs them on the system
**Lua 5.1** with small compatibility shims (`math.mod`, `table.getn`,
`table.foreach`, `table.foreachi`, `string.gfind`) instead of regex parsing.

```
sds_preprocess.c/.h   strip // and /* */ comments, expand #include
sds_lua.c/.h          owned Lua 5.1 state + 5.0 compatibility shims (C)
sds_params.*          shaderParam values mirrored for the renderer
sds_render_graph.*    render-target descriptors + recorded pass commands
sds_bindings.*        native Sushi API bindings and unknown-call logging
sds_runtime.*         archive loading, per-file Initialize semantics, entry points
```

## Loading semantics

`#include` is not textually flattened. Each included file is loaded as its own
script, its `Initialize` runs immediately, and the global is removed before the
parent file executes. This matches the original engine and is required for
state such as `shadowMap` to exist.

## Native API

Implemented bindings include screen size, world time, camera/view queries,
vector/matrix constructors, `shaderParam`, `CreateColorBuffer`,
`CreateZBuffer`, `SetRenderTarget`, viewport/scissor/clear state,
`DrawScene` / `DrawObjects` / `DrawQuad` / `DrawReflections` / `DrawParticles`,
`SetProjectionBasedOnViewport`, `ErrorLog`, UI object constructors, and the
matrix/vector helpers.

Global call names found in a script but not bound are replaced with a logger.
Every call is printed once and recorded in `ScriptContext::unknownCalls`; no
engine function is silently swallowed.

## Render graph

The script's FBO and pass calls are recorded as `RenderTargetDesc` +
`PassCommand` entries. Targets are descriptors, not eagerly allocated FBOs, so
a demo that creates many buffers does not allocate GPU memory it never uses.
The renderer currently consumes the script `shaderParam` values (fog, HDR
lightmap curve, and the `NoGlowToneMap` post brightness rescale); replaying the
recorded pass graph is the next step.

## Current limits

- Only the first frame entry points are called (`DrawNormal` for demos with
  `Normal.sds`). Other per-chapter script functions are available but not
  scheduled yet.
- `SetClearStencil` is the only Toy Shop API still unbound in the tested frame.
- UI bindings are inert (no window is drawn by the runtime).
