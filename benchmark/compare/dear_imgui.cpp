#include <imgui.h>
#include <chrono>

// main.cpp's windows in dear imgui

const char* imgui_version() { return IMGUI_VERSION; }

static bool on[10];
static float value[10];
static int picked[4];
static char typed[4][256];

static void sixty() {
	for (int i = 0; i < 20; i++) {
		ImGui::PushID(i);
		ImGui::Button("A button");
		if (i % 5 != 4)
			ImGui::SameLine();
		ImGui::PopID();
	}
	for (int i = 0; i < 10; i++) {
		ImGui::PushID(100 + i);
		ImGui::Checkbox("A checkbox", &on[i]);
		ImGui::PopID();
	}
	for (int i = 0; i < 10; i++) {
		ImGui::PushID(200 + i);
		ImGui::SliderFloat("A slider", &value[i], 0.f, 1.f);
		ImGui::PopID();
	}
	static const char* const names[] = { "One", "Two", "Three" };
	for (int i = 0; i < 4; i++) {
		ImGui::PushID(300 + i);
		ImGui::Combo("A combo", &picked[i], names, 3);
		ImGui::PopID();
	}
	for (int i = 0; i < 4; i++) {
		ImGui::PushID(400 + i);
		ImGui::InputText("A text box", typed[i], sizeof(typed[i]));
		ImGui::PopID();
	}
	for (int i = 0; i < 12; i++)
		ImGui::TextUnformatted("A line of text that's as long as they are most of the time");
}

static void many() {
	for (int i = 0; i < 20000; i++) {
		ImGui::PushID(i);
		ImGui::Checkbox("Row", &on[0]);
		ImGui::PopID();
	}
}

double imgui_frame(int window, float x, float y) {
	if (!ImGui::GetCurrentContext()) {
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = ImVec2(800.f, 1200.f);
		io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
	}
	ImGuiIO& io = ImGui::GetIO();
	io.DeltaTime = 1.f / 60.f;
	io.AddMousePosEvent(x, y);
	const auto begin = std::chrono::steady_clock::now();
	ImGui::NewFrame();
	ImGui::SetNextWindowPos(ImVec2(0.f, 0.f));
	ImGui::SetNextWindowSize(io.DisplaySize);
	ImGui::Begin("Compared", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
	window == 0 ? sixty() : many();
	ImGui::End();
	ImGui::Render();
	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
	for (ImTextureData* const texture : ImGui::GetPlatformIO().Textures) // nobody draws it
		if (texture->Status != ImTextureStatus_OK) {
			texture->SetTexID((ImTextureID)1);
			texture->SetStatus(ImTextureStatus_OK);
		}
	return seconds;
}
