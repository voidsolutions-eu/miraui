#include "compiler.h"
#include <SPIRV/GlslangToSpv.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#ifdef __EMSCRIPTEN__
#include <spirv_glsl.hpp>
#endif

// for effects::rewrite(): hlsl to spir-v, like glslangValidator does it when an app is built, and for a browser on to glsl like
// spirv-cross. see cmake/miraui_add_shader.cmake. only in apps with miraui_add_shader_compiler()

using namespace mira;
using namespace mira::effects;

namespace {
    class t_includer final : public glslang::TShader::Includer {
    public:
        t_includer(const std::string& file, const std::string& code) : files(file, code) {}
        IncludeResult* includeLocal(const char* name, const char*, size_t) override {
            std::string_view text;
            return files.find(name, &text) ? new IncludeResult(name, text.data(), text.size(), nullptr) : nullptr;
        }
        IncludeResult* includeSystem(const char* name, const char* from, size_t depth) override { return includeLocal(name, from, depth); }
        void releaseInclude(IncludeResult* result) override { delete result; }
    private:
        t_included files;
    };
}

#ifdef __EMSCRIPTEN__
static bool to_glsl(std::vector<unsigned int> spirv, std::vector<char>* out, std::string* printed) {
    try {
        spirv_cross::CompilerGLSL compiler(std::move(spirv));
        spirv_cross::CompilerGLSL::Options options;
        options.version = 300;
        options.es = true;
        compiler.set_common_options(options);
        // webgl finds these by their names, see cmake/shader_for_web.cmake
        const spirv_cross::ShaderResources all = compiler.get_shader_resources();
        for (const spirv_cross::Resource& texture : all.sampled_images)
            compiler.set_name(texture.id, "unit" + std::to_string(compiler.get_decoration(texture.id, spv::DecorationBinding)));
        for (const spirv_cross::Resource& passed : all.stage_inputs)
            compiler.set_name(passed.id, compiler.get_decoration(passed.id, spv::DecorationLocation) == 0 ? "passed_col" : "passed_uv");
        const std::string glsl = compiler.compile();
        out->assign(glsl.begin(), glsl.end());
        return true;
    }
    catch (const std::exception& error) { // something webgl 2 doesn't have
        *printed = error.what();
        return false;
    }
}
#endif

bool mira::effects::compile_shader(const std::string& main, const std::string& file, const std::string& code, std::vector<char>* out, std::string* printed) {
    [[maybe_unused]] static const bool started = glslang::InitializeProcess();
    const char* const text = main.c_str(), * const name = "generated";
    const int size = (int)main.size();
    glslang::TShader shader(EShLangFragment);
    shader.setStringsWithLengthsAndNames(&text, &size, &name, 1);
    shader.setEnvInput(glslang::EShSourceHlsl, EShLangFragment, glslang::EShClientVulkan, 100);
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_0);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
    shader.setEntryPoint("main");
    shader.setTextureSamplerTransformMode(EShTexSampTransUpgradeTextureRemoveSampler);
#ifdef __EMSCRIPTEN__
    shader.setPreamble("#define WEB 1\n");
#endif
    const EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules | EShMsgReadHlsl);
    t_includer includer(file, code);
    glslang::TProgram program;
    program.addShader(&shader);
    if (!shader.parse(GetDefaultResources(), 100, false, messages, includer) || !program.link(messages)) {
        *printed = std::string(shader.getInfoLog()) + program.getInfoLog();
        return false;
    }
    std::vector<unsigned int> spirv;
    glslang::GlslangToSpv(*program.getIntermediate(EShLangFragment), spirv);
#ifdef __EMSCRIPTEN__
    return to_glsl(std::move(spirv), out, printed);
#else
    out->resize(spirv.size() * sizeof(spirv[0]));
    memcpy(out->data(), spirv.data(), out->size());
    return true;
#endif
}
