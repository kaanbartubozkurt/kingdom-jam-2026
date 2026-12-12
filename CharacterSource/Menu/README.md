# SCAPEGOAT menu artwork

The front-end Slate screens layer `T_MenuCharacters` over `T_MenuCourtyard`. Both are in `/Game/Scapegoat/UI/Menu`. Set `MenuBackdrop` on the menu game mode to swap in the final courtyard image independently of the cast and layout. The renders share a 1140 × 1080 frame. The portrait includes transparent contact shadows, so a replacement plate works best with similar floor placement.

`render_menu_art.py` poses the existing derived king and goat rigs and builds the backdrop from original geometry. Run it in Blender 5.3 from the project directory.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe' --background --disable-autoexec --python-exit-code 1 --python CharacterSource/Menu/render_menu_art.py -- --out Saved/SG27A/Source
```

Pass `--cast-only` after `--` to render the king and goat without rebuilding the courtyard plate.

Reimport the PNGs over their existing texture assets with UI compression, the UI texture group, no mipmaps, and Never Stream enabled. The character rig files and gameplay courtyard are shared inputs and stay in their existing locations.
