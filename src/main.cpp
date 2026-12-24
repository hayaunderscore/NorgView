#include <chrono>
#include <cstdint>
#include <future>

#include "formats/context.hpp"
#include "formats/organya.hpp"
#include "formats/piyopiyo.hpp"
#include "formats/playlist.hpp"
#include "formats/pxtone.hpp"
#include "pxtnError.h"
#include "thirdparty/imgui/imgui.h"
#include "thirdparty/imgui/rlImGui.h"

#include "thirdparty/miniaudio.h"
#include "thirdparty/organya.h"

#include "timestamp.h"
#include <battery/embed.hpp>
#include <memory>
#include <nfd.h>
#include <nfd.hpp>
#include <raylib.h>
#include <raymath.h>

#define SCREEN_WIDTH					320
#define SCREEN_HEIGHT					240
#define SCREEN_HEIGHT_PADDING			19 // The menu bar is about 19 pixels, soo

#define ORGANYA_SAMPLE_RATE				44100
#define ORGANYA_VISUALIZER_MILLISECONDS 50
#define ORGANYA_VISUALIZER_AMPLITUDE	100

#define ORGANYA_VIEW_SIZE				2048
#define ORGANYA_DRAW_SIZE				1024

#define SONG_DISPLAY_FORMAT				"♪ %s"
#define PLAYLIST_DISPLAY_FORMAT			"= %s ="
#define WINDOW_TITLE					"NorgView"

#define PROGRESS_BAR_HEIGHT				5

static ma_device device;

static int volume = 100;
static int lastVolume = 100;

static float visualBuffer[ORGANYA_VIEW_SIZE] = { 0 };
static bool loadedSong = false;
static ma_mutex mutex;

static Font fon;

static std::shared_ptr<MusicContext> currentContext;
static std::unique_ptr<Playlist> currentPlaylist;
std::string songTitleWithPrefix;
std::string playlistTitleWithPrefix;

// This is defined later
static bool SetDisplayPropertiesFromRaylib(void);
static nfdwindowhandle_t GetRaylibParentWindow(void);

static void updateText(const std::string& title)
{
	if (title.empty()) {
		songTitleWithPrefix = "";
		playlistTitleWithPrefix = "";
		SetWindowTitle(WINDOW_TITLE);
		return;
	}

	playlistTitleWithPrefix = "";

	std::string codepointLoad = "";

	songTitleWithPrefix = TextFormat(SONG_DISPLAY_FORMAT, title.c_str());
	codepointLoad += songTitleWithPrefix;

	if (currentPlaylist && currentPlaylist->valid()) {
		playlistTitleWithPrefix = TextFormat(PLAYLIST_DISPLAY_FORMAT, currentPlaylist->getPlaylistName().c_str());
		codepointLoad += playlistTitleWithPrefix;
	}

	int codepointCount = 0;
	int* codepoints = LoadCodepoints(codepointLoad.c_str(), &codepointCount);
	auto fontMem = b::embed<"resources/unifont.otf">().vec(); // It's probably a waste constantly creating this but fuck it
	if (IsFontValid(fon))
		UnloadFont(fon);
	fon = LoadFontFromMemory(".otf", fontMem.data(), fontMem.size(), 16, codepoints, codepointCount);
	UnloadCodepoints(codepoints);

	SetWindowTitle((WINDOW_TITLE + std::string(" - ") + title).c_str());
}

static Texture2D pic;
static bool lastLoadedIsPlaylist = false;

static Texture2D updatePicture(const std::string& picPath)
{
	Texture2D tex;
	// std::string picPath = GetApplicationDirectory() + std::string("background.png");
	if (FileExists(picPath.c_str())) {
		tex = LoadTexture(picPath.c_str());
	}
	if (!IsTextureValid(tex)) {
		auto picMem = b::embed<"resources/background.png">().vec();
		Image img = LoadImageFromMemory(".png", picMem.data(), picMem.size());
		tex = LoadTextureFromImage(img);
		UnloadImage(img);
		TraceLog(LOG_INFO, "not found");
	}
	return tex;
}

static int loadSong(const char* path)
{
	lastLoadedIsPlaylist = currentPlaylist->valid();

	std::string ext = GetFileExtension(path);

	ma_mutex_lock(&mutex);

	// Initialize any contexts we need atm
	if (ext == ".org") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_ORGANYA)
			currentContext.reset(new OrganyaContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != ORG_RESULT_SUCCESS) {
			loadedSong = false;
			return 1;
		}
	} else if (ext == ".pmd") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_PIYOPIYO)
			currentContext.reset(new PiyoPiyoContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != 0) {
			loadedSong = false;
			return 1;
		}
	} else if (ext == ".ptcop") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_PXTONE)
			currentContext.reset(new PxtnContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != pxtnOK) {
			loadedSong = false;
			return 1;
		}
	} else if (ext == ".m3u" || ext == ".m3u8" || ext == ".p3u8") {
		int err = currentPlaylist->loadPlaylist(path);
		if (err != 0) {
			loadedSong = false;
			return 1;
		}
	} else {
		TraceLog(LOG_ERROR, "Invalid file!");
		return 1;
	}

	ma_mutex_unlock(&mutex);

	loadedSong = true;
	if (currentPlaylist->valid()) {
		currentContext = currentPlaylist->getContext();
		if (FileExists(currentPlaylist->getAlbumPath().c_str())) {
			if (IsTextureValid(pic))
				UnloadTexture(pic);
			pic = updatePicture(currentPlaylist->getAlbumPath());
		}
	} else {
		currentContext->play();
		currentPlaylist->updateContext(currentContext);
		if (lastLoadedIsPlaylist) {
			if (IsTextureValid(pic))
				UnloadTexture(pic);
			pic = updatePicture(GetApplicationDirectory() + std::string("background.png"));
		}
	}

	auto title = currentPlaylist->valid() ? currentPlaylist->getCurrentSongName() : currentContext->getSongInfo().title;
	updateText(title);

	return 0;
}

static void updatePlaylist(bool force = false)
{
	if (currentPlaylist->checkForNewSong() || force) {
		int err = currentPlaylist->nextSong();
		if (err > 0) {
			currentContext->pause();
			updateText("");
			return;
		}
		updateText(currentPlaylist->valid() ? currentPlaylist->getCurrentSongName() : currentContext->getSongInfo().title);
	}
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
static std::string lastDirectory;

static std::string handleFileSelection()
{
	nfdu8char_t* outPath;
	nfdu8filteritem_t filters[] = { { "Pixel Music Formats", "org,pmd,ptcop,p3u8" }, { "Organya Music", "org" }, { "PiyoPiyo Music", "pmd" }, { "PxTone Music", "ptcop" }, { "Playlist", "m3u,m3u8,p3u8" } };
	nfdopendialogu8args_t args { 0 };
	args.filterList = filters;
	args.filterCount = 5;
	args.parentWindow = GetRaylibParentWindow();
	nfdresult_t result = NFD_OpenDialogU8_With(&outPath, &args);
	if (result == NFD_OKAY) {
		std::string r = std::string(outPath);
		NFD_FreePathU8(outPath);
		return r;
	}
	return "";
}

constexpr const char* aboutText = "NorgView\n" BUILD_DATE "\n"
								  "by Ellen32G";
constexpr const char* creditsText = "raylib\n"
									"miniaudio\n"
									"Dear ImGui\n"
									"nativefiledialog\n"
									"organya.h";

static bool aboutDialogShown = false;
static float s16tof32 = 1.0 / 32767.0;
static volatile uint64_t write = 0;

static void audio_callback(struct ma_device* device, void* out, const void* in, ma_uint32 len)
{
	ma_mutex_lock(&mutex);
	if (currentPlaylist && currentPlaylist->valid())
		currentPlaylist->callback(out, len);
	else if (currentContext != nullptr)
		currentContext->callback(out, len);
	ma_mutex_unlock(&mutex);

	short* samples = (short*)out;
	for (size_t i = 0; i < len; i++) {
		float mono = 0.5f * ((samples[i * 2] * s16tof32) + (samples[i * 2 + 1] * s16tof32));
		visualBuffer[write & (ORGANYA_VIEW_SIZE - 1)] = mono;
		write += 1;
	}
}

int main(void)
{
	ma_device_config config;

	NFD_Init();

	// SetConfigFlags(FLAG_VSYNC_HINT);
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT + SCREEN_HEIGHT_PADDING, WINDOW_TITLE);

	SetDisplayPropertiesFromRaylib();

	auto iconMem = b::embed<"resources/icon.png">().vec();
	Image icon = LoadImageFromMemory(".png", iconMem.data(), iconMem.size());
	SetWindowIcon(icon);

	lastDirectory = GetApplicationDirectory();
	// InitAudioDevice();

	currentContext = std::make_unique<MusicContext>();
	currentPlaylist = std::make_unique<Playlist>(currentContext);

	// Init miniaudio
	config = ma_device_config_init(ma_device_type_playback);
	config.playback.pDeviceID = NULL;
	config.playback.format = ma_format_s16;
	config.playback.channels = 2;
	config.sampleRate = ORGANYA_SAMPLE_RATE;
	config.dataCallback = audio_callback;
	config.pUserData = NULL;

	if (ma_device_init(NULL, &config, &device) != MA_SUCCESS) {
		TraceLog(LOG_FATAL, "MINIAUDIO: Failed to initialize audio device!");
		return 0;
	}

	ma_device_start(&device);

	ma_mutex_init(&mutex);

	// Init le picture
	pic = updatePicture(GetApplicationDirectory() + std::string("background.png"));

	rlImGuiSetup(true);
	ImGui::GetIO().IniFilename = NULL;

	SetTargetFPS(60);

	float view[ORGANYA_DRAW_SIZE];
	bool dragging = false;

	while (!WindowShouldClose()) {
		if (lastVolume != volume) {
			lastVolume = volume;
			ma_device_set_master_volume(&device, volume / 100.0f);
		}

		if (currentPlaylist && currentPlaylist->valid()) {
			updatePlaylist();
		}

		monitorSongDropping();

		if (isInFileSelection && fileSelectionFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
			std::string result = fileSelectionFuture.get();
			if (!result.empty())
				loadSong(result.c_str());
			isInFileSelection = false;
		}

		const uint64_t slack = ORGANYA_DRAW_SIZE / 2;
		uint64_t end = write;
		uint64_t start = end - ORGANYA_DRAW_SIZE - slack;

		// stabilize the display
		uint64_t trig = start;
		for (size_t i = start; i < end - slack; i++) {
			float a = visualBuffer[i & (ORGANYA_VIEW_SIZE - 1)];
			float b = visualBuffer[(i + 1) & (ORGANYA_VIEW_SIZE - 1)];
			if (a <= 0.0f && b > 0.0f) {
				trig = i;
				break;
			}
		}

		// Determine seek positions n such
		Rectangle musicPosRect = { 0, SCREEN_HEIGHT_PADDING + SCREEN_HEIGHT - PROGRESS_BAR_HEIGHT, SCREEN_WIDTH, PROGRESS_BAR_HEIGHT };
		float songDuration = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackLength() : currentContext->getSongDuration();
		float songPosition = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackPosition() : currentContext->getCurrentTime();
		bool check = currentContext.get() != nullptr;
		if (currentPlaylist && currentPlaylist->valid())
			check = !currentPlaylist->ended();

		if (check && songDuration > 0) {
			if (CheckCollisionPointRec(GetMousePosition(), musicPosRect)) {
				if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
					dragging = true;
				}
			}
			if (dragging) {
				if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
					// seek to probable position
					float position = musicPosRect.x + GetMouseX();
					position = Clamp(position, musicPosRect.x, musicPosRect.width) / musicPosRect.width;
					if (currentPlaylist->valid()) {
						position *= songDuration;
						currentPlaylist->setCurrentTrackPosition(position);
					} else {
						position *= songDuration;
						currentContext->seek(position);
					}
					dragging = false;
				}
			}
		}

		BeginDrawing();

		ClearBackground(RAYWHITE);

		DrawTexturePro(pic, { 0, 0, (float)pic.width, (float)pic.height }, { 0, SCREEN_HEIGHT_PADDING, SCREEN_WIDTH, SCREEN_HEIGHT }, { }, 0.0, WHITE);

		BeginBlendMode(BLEND_SUBTRACT_COLORS);

		int cols = SCREEN_WIDTH;
		static Vector2 pts[SCREEN_WIDTH * 2 + 1];
		int n = 0;
		const float centerY = SCREEN_HEIGHT / 2.0 + SCREEN_HEIGHT_PADDING;

		for (size_t c = 0; c < cols; c++) {
			uint64_t a = trig + (c * ORGANYA_DRAW_SIZE / cols);
			uint64_t b = trig + ((c + 1) * ORGANYA_DRAW_SIZE / cols);
			if (b == a)
				b = a + 1;
			float low = 1e9f, high = -1e9f;
			for (size_t i = a; i < b; i++) {
				float v = visualBuffer[i & (ORGANYA_VIEW_SIZE - 1)];
				if (v < low)
					low = v;
				if (v > high)
					high = v;
			}
			pts[n++] = { (float)c, centerY - low * ORGANYA_VISUALIZER_AMPLITUDE };
			pts[n++] = { (float)c, centerY - high * ORGANYA_VISUALIZER_AMPLITUDE };
		}
		DrawLineStrip(pts, n, BLUE);

		// progress bar lol!
		if (check && songDuration > 0) {
			DrawRectangleRec(musicPosRect, ColorAlpha(BLUE, 0.5f));
			// display loop point
			if (currentContext->getLoopPoint() > 0 && !currentPlaylist->valid()) {
				int pos = (currentContext->getLoopPoint() / songDuration) * SCREEN_WIDTH;
				DrawLine(pos, SCREEN_HEIGHT_PADDING + SCREEN_HEIGHT - PROGRESS_BAR_HEIGHT, pos, SCREEN_HEIGHT_PADDING + SCREEN_HEIGHT, ORANGE);
			}
			// actually set progress
			int progress = (songPosition / songDuration) * SCREEN_WIDTH;
			Color color = BLUE;
			if (dragging) {
				color = WHITE;
				progress = musicPosRect.x + GetMouseX();
				progress = Clamp(progress, musicPosRect.x, musicPosRect.width);
			}
			musicPosRect.width = progress;
			DrawRectangleRec(musicPosRect, color);
		}

		EndBlendMode();

		if (IsFontValid(fon)) {
			if (!songTitleWithPrefix.empty()) {
				DrawTextEx(fon, songTitleWithPrefix.c_str(), { 10 + 1, SCREEN_HEIGHT_PADDING + 10 + 1 }, 16, 0, BLUE);
				DrawTextEx(fon, songTitleWithPrefix.c_str(), { 10, SCREEN_HEIGHT_PADDING + 10 }, 16, 0, BLACK);
			}
			if (!playlistTitleWithPrefix.empty()) {
				DrawTextEx(fon, playlistTitleWithPrefix.c_str(), { 10 + 1, SCREEN_HEIGHT_PADDING + 10 + 1 + 16 }, 16, 0, BLUE);
				DrawTextEx(fon, playlistTitleWithPrefix.c_str(), { 10, SCREEN_HEIGHT_PADDING + 10 + 16 }, 16, 0, BLACK);
			}
		}

		rlImGuiBegin();

		if (ImGui::BeginMainMenuBar()) {
			if (ImGui::MenuItem("Load") && !isInFileSelection) {
				fileSelectionFuture = std::async(std::launch::async, handleFileSelection);
				isInFileSelection = true;
			}
			check = loadedSong;
			if (currentPlaylist && currentPlaylist->valid())
				check = !currentPlaylist->ended();
			if (check) {
				if (ImGui::BeginMenu("Controls")) {
					if (ImGui::MenuItem("Rewind")) {
						if (currentPlaylist->valid())
							currentPlaylist->setCurrentTrackPosition(0.0);
						else
							currentContext->seek(0.0);
					}
					if (ImGui::MenuItem("Play")) {
						currentContext->play();
					}
					if (ImGui::MenuItem("Pause")) {
						currentContext->pause();
					}
					if (currentPlaylist && currentPlaylist->valid()) {
						if (ImGui::MenuItem("Next")) {
							updatePlaylist(true);
						}
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu("Volume")) {
					ImGui::SliderInt("##vol", &volume, 0, 100);
					ImGui::EndMenu();
				}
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
	if (IsFontValid(fon))
		UnloadFont(fon);
	UnloadImage(icon);
	UnloadTexture(pic);
	// CloseAudioDevice();
	ma_mutex_uninit(&mutex);
	ma_device_uninit(&device);
	NFD_Quit();
	CloseWindow();

	return 0;
}

#if defined(__linux__)
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3native.h>
#endif

// NFD helpers (should probably put this in a separate file...)
static bool SetDisplayPropertiesFromRaylib(void)
{
#if defined(__linux__)
	if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
		NFD_SetWaylandDisplay(glfwGetWaylandDisplay());
	}
	return true;
#else
	return true;
#endif
}

static nfdwindowhandle_t GetRaylibParentWindow(void)
{
	nfdwindowhandle_t handle { };
#if defined(WIN32)
	handle.type = NFD_WINDOW_HANDLE_TYPE_WINDOWS;
	handle.handle = GetWindowHandle();
#elif defined(__linux__)
	if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND) {
		handle.type = NFD_WINDOW_HANDLE_TYPE_WAYLAND;
	} else {
		handle.type = NFD_WINDOW_HANDLE_TYPE_X11;
	}
	handle.handle = GetWindowHandle();
#elif defined(__APPLE__)
	handle.type = NFD_WINDOW_HANDLE_TYPE_COCOA;
	handle.handle = GetWindowHandle();
#endif
	return handle;
}
