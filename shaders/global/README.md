# `Shaders/Global/*.ssh`

Inventory from the subsurface-scattering archive (30 shader files total).
The original `.ssh` sources are not part of this repository, so no module here
claims a translation. Add one module per shader when its source is available
and its behavior is actually ported.

| Shader | Variants (inventory) | Status |
| --- | --- | --- |
| `gBounds.ssh` | `Bounds` | Not implemented |
| `gColor.ssh` | `Normal` | Not implemented |
| `gDebug.ssh` | `OverdrawZ`, `Overdraw`, `DestAlpha` | Not implemented |
| `gDefault.ssh` | `Default` | Not implemented |
| `gGamma.ssh` | `Normal` | Not implemented |
| `gStencilClear.ssh` | `StencilClear` | Not implemented |
| `gText.ssh` | `Normal`, `NormalBG` | Not implemented |
| `gTexture.ssh` | 14 variants (see `sub-shaders-list`) | Not implemented |
| `gTFactor.ssh` | `Normal`, `NormalForceZ`, `NormalForceZNoMulti`, `NormalNoZ`, `TransNoZ` | Not implemented |
| `gWireFrame.ssh` | `WireFrame`, `WireFrameZ`, `WireFrameZShadow` | Not implemented |
| `qCredits.ssh` | see inventory | Not implemented |
| `tScrollingCreditsText.ssh` | see inventory | Not implemented |

The renderer currently classifies unknown global shaders as `ShaderMode::Generic`.
