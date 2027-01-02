miraui_app(mira_ui main.cpp main_window.cpp sidebar.cpp actions.cpp press.cpp sigil.cpp glow.cpp page_press.cpp page_abyss.cpp page_dust.cpp page_index.cpp
    page_shaders.cpp page_look.cpp shader_text.cpp NAME "Mira UI" TEST test.cpp)
miraui_add_shader(mira_ui shaders/afterglow.hlsl shaders/blot.hlsl shaders/cells.hlsl shaders/dusk.hlsl shaders/fire.hlsl shaders/foil.hlsl shaders/halftone.hlsl shaders/hole.hlsl shaders/horizon.hlsl shaders/press.hlsl
    shaders/rain.hlsl shaders/roll.hlsl shaders/sheet.hlsl shaders/silk.hlsl shaders/wave.hlsl)
