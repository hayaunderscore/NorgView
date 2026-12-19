#include <chrono>
#include <cstdint>
#include <future>

#include "thirdparty/imgui/imgui.h"
#include "thirdparty/imgui/rlImGui.h"

#include "thirdparty/tinyfiledialogs.h"

#define ORGANYA_IMPLEMENTATION
#include "thirdparty/organya.h"

#include <battery/embed.hpp>
#include <raylib.h>

#define SCREEN_WIDTH					320
#define SCREEN_HEIGHT					240
#define SCREEN_HEIGHT_PADDING			19 // The menu bar is about 19 pixels, soo

#define ORGANYA_SAMPLE_RATE				44100
#define ORGANYA_VISUALIZER_MILLISECONDS 100
#define ORGANYA_VISUALIZER_AMPLITUDE	100

static float visualBuffer[ORGANYA_SAMPLE_RATE] = { 0 };
static organya_context ctx;
static organya_comments* ctxComments;
static bool loadedSong = false;

static void organya_callback(void* samples, unsigned int len)
{
	organya_context_generate_samples(&ctx, (float*)samples, len);

	for (unsigned int i = 0; i < ORGANYA_SAMPLE_RATE - len; i++)
		visualBuffer[i] = visualBuffer[i + len];
	for (unsigned int i = 0; i < len; i++)
		visualBuffer[ORGANYA_SAMPLE_RATE - len + i] = ((float*)samples)[i];
}

static Font fon;

static struct {
	std::string title;
} songInfo;

static int loadSong(const char* path)
{
	int err = organya_context_load_song_file(&ctx, path);
	if (err != ORG_RESULT_SUCCESS) {
		TraceLog(LOG_ERROR, "ORGANYA: Failed to load organya file! (%d)", err);
		loadedSong = false;
		return err;
	}

	loadedSong = true;

	organya_context_resume(&ctx);
	ctxComments = organya_context_get_song_comments(&ctx);

	// For now only check the song title lmao
	songInfo.title = "♪ " + std::string(ctxComments->title[0] ? ctxComments->title : GetFileNameWithoutExt(path));

	// Create font based on codepoints
	// Should handle JP characters just fine

	int codepointCount = 0;
	int* codepoints = LoadCodepoints(songInfo.title.c_str(), &codepointCount);
	auto fontMem = b::embed<"resources/unifont.otf">().vec(); // It's probably a waste constantly creating this but fuck it
	if (IsFontValid(fon))
		UnloadFont(fon);
	fon = LoadFontFromMemory(".otf", fontMem.data(), fontMem.size(), 16, codepoints, codepointCount);

	return ORG_RESULT_SUCCESS;
}

static void monitorSongDropping()
{
	if (!IsFileDropped())
		return;

	FilePathList paths = LoadDroppedFiles();
	loadSong(paths.paths[0]);
	UnloadDroppedFiles(paths);
}

static std::future<std::string> fileSelectionFuture;
static bool isInFileSelection;

static std::string handleFileSelection()
{
	char const* filters[2] = { "*.org" };
	const char* file = tinyfd_openFileDialog("Load Organya File", GetApplicationDirectory(), 1, filters, "Organya File", 0);
	return file == NULL ? "" : std::string(file);
}

static void updateFlags(uint32_t flags)
{
	ctx.compat_flags = flags;
	// Update specific things
	ctx.org_volume = (flags & ORG_COMPAT_LEGACY_VOLUME) ? 0x7F : 100;
	ctx.volume_ramp = (flags & ORG_COMPAT_NO_VOLUME_RAMP) ? 1 : (org_uint32)(ctx.sample_rate * 0.004F);
}

constexpr const char* aboutText = "NorgView\n"
								  "2026/12/20\n"
								  "by Ellen32G";
constexpr const char* creditsText = "raylib\n"
									"ImGui\n"
									"tinyfiledialogs\n"
									"organya.h";

static bool aboutDialogShown = false;

int main(void)
{
	SetConfigFlags(FLAG_VSYNC_HINT);
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT + SCREEN_HEIGHT_PADDING, "NorgView");
	InitAudioDevice();

	// Init le picture
	Texture2D pic = { };
	std::string picPath = GetApplicationDirectory() + std::string("background.png");
	if (FileExists(picPath.c_str())) {
		pic = LoadTexture(picPath.c_str());
	}
	if (!IsTextureValid(pic)) {
		auto picMem = b::embed<"resources/background.png">().vec();
		Image img = LoadImageFromMemory(".png", picMem.data(), picMem.size());
		pic = LoadTextureFromImage(img);
		UnloadImage(img);
	}

	// Set up audio stream that will serve as our organya player
	AudioStream org = LoadAudioStream(ORGANYA_SAMPLE_RATE, 32, 2);
	PlayAudioStream(org);

	SetAudioStreamCallback(org, organya_callback);

	// Set up organya player itself
	if (organya_context_init_ex(&ctx, ORG_COMPAT_LEGACY_PAUSING) != ORG_RESULT_SUCCESS) {
		TraceLog(LOG_FATAL, "ORGANYA: Could not initialize organya player!");
		return 0;
	}

	organya_context_set_sample_rate(&ctx, ORGANYA_SAMPLE_RATE);
	organya_context_set_interpolation(&ctx, ORG_INTERPOLATION_CUBIC);
	organya_context_set_volume(&ctx, 1.0);
	ctxComments = &ctx.song.comments;

	int err = 0;
	std::string soundbankPath = GetApplicationDirectory() + std::string("default.wdb");
	if (FileExists(soundbankPath.c_str())) {
		err = organya_context_load_soundbank_file(&ctx, soundbankPath.c_str());
	}
	if (err != ORG_RESULT_SUCCESS || !FileExists(soundbankPath.c_str())) {
		auto soundbank = b::embed<"resources/default.wdb">().vec();
		err = organya_context_read_soundbank(&ctx, (const org_uint8*)soundbank.data(), soundbank.size());
	}

	if (err != ORG_RESULT_SUCCESS) {
		TraceLog(LOG_FATAL, "ORGANYA: Could not initialize the default soundfont!");
		organya_context_deinit(&ctx);
		return 0;
	}

	rlImGuiSetup(true);
	ImGui::GetIO().IniFilename = NULL;

	// SetTargetFPS(60);

	TraceLog(LOG_INFO, "ORGANYA: Successfully initialized");
	while (!WindowShouldClose()) {
		monitorSongDropping();

		if (isInFileSelection && fileSelectionFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
			std::string result = fileSelectionFuture.get();
			if (!result.empty())
				loadSong(result.c_str());
			isInFileSelection = false;
		}

		BeginDrawing();

		ClearBackground(RAYWHITE);

		DrawTexturePro(pic, { 0, 0, (float)pic.width, (float)pic.height }, { 0, SCREEN_HEIGHT_PADDING, SCREEN_WIDTH, SCREEN_HEIGHT }, { }, 0.0, WHITE);

		BeginBlendMode(BLEND_SUBTRACT_COLORS);

		for (int i = 0; i < SCREEN_WIDTH - 1; i++) {
			float centerY = SCREEN_HEIGHT / 2.0 + SCREEN_HEIGHT_PADDING;
			Vector2 startPos = { (float)i, centerY - ORGANYA_VISUALIZER_AMPLITUDE * visualBuffer[ORGANYA_SAMPLE_RATE - ORGANYA_SAMPLE_RATE / ORGANYA_VISUALIZER_MILLISECONDS + i * ORGANYA_SAMPLE_RATE / ORGANYA_VISUALIZER_MILLISECONDS / SCREEN_WIDTH] };
			Vector2 endPos = { (float)(i + 1), centerY - ORGANYA_VISUALIZER_AMPLITUDE * visualBuffer[ORGANYA_SAMPLE_RATE - ORGANYA_SAMPLE_RATE / ORGANYA_VISUALIZER_MILLISECONDS + (i + 1) * ORGANYA_SAMPLE_RATE / ORGANYA_VISUALIZER_MILLISECONDS / SCREEN_WIDTH] };
			DrawLineEx(startPos, endPos, 2.0, BLUE);
		}

		EndBlendMode();

		if (IsFontValid(fon) && !songInfo.title.empty()) {
			DrawTextEx(fon, songInfo.title.c_str(), { 10 + 1, SCREEN_HEIGHT_PADDING + 10 + 1 }, 16, 0, BLUE);
			DrawTextEx(fon, songInfo.title.c_str(), { 10, SCREEN_HEIGHT_PADDING + 10 }, 16, 0, BLACK);
		}

		rlImGuiBegin();

		if (ImGui::BeginMainMenuBar()) {
			if (ImGui::MenuItem("Load") && !isInFileSelection) {
				fileSelectionFuture = std::async(std::launch::async, handleFileSelection);
				isInFileSelection = true;
			}
			if (loadedSong) {
				if (ImGui::MenuItem("Rewind")) {
					organya_context_seek(&ctx, 0.0);
				}
				if (ImGui::MenuItem("Play")) {
					organya_context_resume(&ctx);
				}
				if (ImGui::MenuItem("Pause")) {
					organya_context_pause(&ctx);
				}
				// if (ImGui::BeginMenu("Flags")) {
				// 	if (ImGui::BeginMenu("Tuning")) {
				// 		if (ImGui::MenuItem("Default")) {
				// 			updateFlags(ctx.compat_flags & ~(ORG_COMPAT_1_X_TUNING | ORG_COMPAT_2_X_TUNING));
				// 		}
				// 		if (ImGui::MenuItem("OrgMaker v1.x")) {
				// 			updateFlags((ctx.compat_flags | (ORG_COMPAT_1_X_TUNING)) & ~ORG_COMPAT_2_X_TUNING);
				// 		}
				// 		if (ImGui::MenuItem("OrgMaker v2.x")) {
				// 			updateFlags((ctx.compat_flags | (ORG_COMPAT_2_X_TUNING)) & ~ORG_COMPAT_1_X_TUNING);
				// 		}
				// 		ImGui::EndMenu();
				// 	}
				// 	if (ImGui::MenuItem("CS Percussion", NULL, (ctx.compat_flags & ORG_COMPAT_CS_PERCUSSION))) {
				// 		updateFlags(ctx.compat_flags ^ ORG_COMPAT_CS_PERCUSSION);
				// 	}
				// 	ImGui::EndMenu();
				// }
			}
			if (ImGui::MenuItem("About")) {
				aboutDialogShown = true;
			}
			ImGui::EndMainMenuBar();
		}

		if (aboutDialogShown) {
			ImGui::OpenPopup("About");
			aboutDialogShown = false;
		}

		if (ImGui::BeginPopupModal("About", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::Text(aboutText);
			ImGui::SeparatorText("Libraries");
			ImGui::Text(creditsText);
			ImGui::SetItemDefaultFocus();
			if (ImGui::Button("OK"))
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}

		rlImGuiEnd();

		EndDrawing();
	}

	rlImGuiShutdown();
	organya_context_deinit(&ctx);
	if (IsFontValid(fon))
		UnloadFont(fon);
	UnloadAudioStream(org);
	UnloadTexture(pic);
	CloseAudioDevice();
	CloseWindow();

	return 0;
}
