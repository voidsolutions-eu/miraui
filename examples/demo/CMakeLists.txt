celosui_app(celos_ui main.cpp main_window.cpp sidebar.cpp actions.cpp press.cpp sigil.cpp glow.cpp page_press.cpp page_abyss.cpp page_dust.cpp page_index.cpp
    page_shaders.cpp page_look.cpp shader_text.cpp NAME "Celosia UI" TEST test.cpp)
celosui_add_shader(celos_ui shaders/cells.hlsl shaders/dusk.hlsl shaders/fire.hlsl shaders/foil.hlsl shaders/halftone.hlsl shaders/hole.hlsl shaders/horizon.hlsl shaders/press.hlsl
    shaders/rain.hlsl shaders/sheet.hlsl shaders/silk.hlsl shaders/wave.hlsl)
