#include <SPIRV/GlslangToSpv.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>

#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

// hlsl to spir-v while an app is built, where the system has no glslangValidator that does it. it's called the same way, with what
// miraui_add_shader.cmake wants from it: -D -V -S vert|frag -e main [-I<folder>...] [-D<name>] --auto-sampled-textures [--vn <array>]
// -o <output> <file>. see miraui_find_glslang.cmake

namespace {
    class t_includer final : public glslang::TShader::Includer {
    public:
        std::vector<std::filesystem::path> folders; // after the one of the file it's in

        IncludeResult* includeLocal(const char* name, const char* from, size_t) override {
            IncludeResult* const beside = read(std::filesystem::path(from).parent_path() / name);
            return beside ? beside : includeSystem(name, from, 0);
        }
        IncludeResult* includeSystem(const char* name, const char*, size_t) override {
            for (const std::filesystem::path& folder : folders)
                if (IncludeResult* const found = read(folder / name))
                    return found;
            return nullptr;
        }
        void releaseInclude(IncludeResult* result) override { delete result; }
    private:
        std::deque<std::string> texts;

        IncludeResult* read(const std::filesystem::path& path) {
            if (texts.size() > 200 || !std::filesystem::is_regular_file(path)) // one that includes itself never ends
                return nullptr;
            std::ifstream file(path, std::ios::binary);
            const std::string& text = texts.emplace_back(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return new IncludeResult(path.generic_string(), text.data(), text.size(), nullptr);
        }
    };
}

int main(int argc, char** argv) {
    EShLanguage stage = EShLangFragment;
    std::string input, output, array, defined;
    t_includer includer;
    for (int i = 1; i < argc; i++) {
        const std::string_view given = argv[i];
        const bool has_value = i + 1 < argc;
        if (given == "-S" && has_value)
            stage = std::string_view(argv[++i]) == "vert" ? EShLangVertex : EShLangFragment;
        else if (given == "-e" && has_value)
            i++; // all of them are called main
        else if (given == "-o" && has_value)
            output = argv[++i];
        else if (given == "--vn" && has_value)
            array = argv[++i];
        else if (given.starts_with("-I"))
            includer.folders.push_back(given.substr(2));
        else if (given.starts_with("-D") && given.size() > 2)
            defined.append("#define ").append(given.substr(2)).append("\n");
        else if (!given.starts_with("-"))
            input = given;
    }
    std::ifstream file(input, std::ios::binary);
    const std::string code((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (!file || output.empty()) {
        std::cout << "ERROR: " << input << ":1: '' : it can't be read" << std::endl;
        return 1;
    }

    glslang::InitializeProcess();
    bool works = false;
    {
        const char* const text = code.c_str(), * const name = input.c_str();
        const int size = (int)code.size();
        glslang::TShader shader(stage);
        shader.setStringsWithLengthsAndNames(&text, &size, &name, 1);
        shader.setPreamble(defined.c_str());
        shader.setEnvInput(glslang::EShSourceHlsl, stage, glslang::EShClientVulkan, 100);
        shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_0);
        shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
        shader.setEntryPoint("main");
        shader.setTextureSamplerTransformMode(EShTexSampTransUpgradeTextureRemoveSampler);
        const EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules | EShMsgReadHlsl);
        glslang::TProgram program;
        program.addShader(&shader);
        works = shader.parse(GetDefaultResources(), 100, false, messages, includer) && program.link(messages);
        std::cout << shader.getInfoLog() << program.getInfoLog();
        if (works) {
            std::vector<unsigned int> spirv;
            glslang::GlslangToSpv(*program.getIntermediate(stage), spirv);
            works = array.empty() ? glslang::OutputSpvBin(spirv, output.c_str()) : glslang::OutputSpvHex(spirv, output.c_str(), array.c_str());
        }
    }
    glslang::FinalizeProcess();
    return works ? 0 : 1;
}
