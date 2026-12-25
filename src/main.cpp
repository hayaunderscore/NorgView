#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <future>

#include "colors.hpp"
#include "config.hpp"
#include "formats/context.hpp"
#include "formats/organya.hpp"
#include "formats/piyopiyo.hpp"
#include "formats/playlist.hpp"
#include "formats/pxtone.hpp"
#include "pxtnError.h"

#include "thirdparty/imgui/imgui.h"
#include "thirdparty/imgui/rlImGui.h"
#include "thirdparty/imgui/rlImGuiColors.h"

#include "thirdparty/miniaudio.h"
#include "thirdparty/organya.h"

#include "timestamp.h"
#include <battery/embed.hpp>
#include <memory>
#include <nfd.h>
#include <nfd.hpp>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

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

#define PROGRESS_BAR_HEIGHT				8

static ma_device device;

static int volume = 100;
static int lastVolume = 100;

static float visualBuffer[ORGANYA_VIEW_SIZE] = { 0 };
static bool loadedSong = false;
static ma_mutex mutex;

static Font fon;

static std::shared_ptr<MusicContext> currentContext;
static std::unique_ptr<Playlist> currentPlaylist;
static Config conf;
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
static Image defaultPic;
static Texture2D progressPic;
static bool lastLoadedIsPlaylist = false;

static Texture2D updatePicture(const std::string& picPath)
{
	Texture2D tex;
	// std::string picPath = GetApplicationDirectory() + std::string("background.png");
	if (FileExists(picPath.c_str())) {
		tex = LoadTexture(picPath.c_str());
	} else {
		tex = LoadTextureFromImage(defaultPic);
	}
	return tex;
}

static int loadSong(const char* path)
{
	lastLoadedIsPlaylist = currentPlaylist->valid();

	std::string ext = GetFileExtension(path);

	ma_mutex_lock(&mutex);

	loadedSong = false;

	// Initialize any contexts we need atm
	if (ext == ".org") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_ORGANYA)
			currentContext.reset(new OrganyaContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != ORG_RESULT_SUCCESS) {
			return 1;
		}
	} else if (ext == ".pmd") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_PIYOPIYO)
			currentContext.reset(new PiyoPiyoContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != 0) {
			return 1;
		}
	} else if (ext == ".ptcop") {
		if (currentContext->getContextType() != MusicContext::Type::CONTEXT_PXTONE)
			currentContext.reset(new PxtnContext());
		currentPlaylist.reset(new Playlist(currentContext));
		int err = currentContext->loadFile(path);
		if (err != pxtnOK) {
			return 1;
		}
	} else if (ext == ".m3u" || ext == ".m3u8" || ext == ".p3u8") {
		int err = currentPlaylist->loadPlaylist(path);
		if (err != 0) {
			return 1;
		}
	} else {
		TraceLog(LOG_ERROR, "Invalid file!");
		return 1;
	}

	loadedSong = true;
	currentPlaylist->setShuffle(conf.shuffle);
	// Push a song change so that we can trigger shuffle
	if (conf.shuffle && currentPlaylist->valid()) {
		currentPlaylist->nextSong();
	}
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
			;
			pic = updatePicture(GetApplicationDirectory() + std::string("background.png"));
		}
	}

	auto title = currentPlaylist->valid() ? currentPlaylist->getCurrentSongName() : currentContext->getSongInfo().title;
	updateText(title);
	TraceLog(LOG_INFO, "BPM %.2f", currentContext->getBPM());

	ma_mutex_unlock(&mutex);

	return 0;
}

static void updatePlaylist(int force = 0)
{
	if (currentPlaylist->checkForNewSong() || (force != 0)) {
		int err = currentPlaylist->nextSong(force == 0 ? 1 : force);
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

constexpr const char* aboutText = WINDOW_TITLE "\n" BUILD_DATE "\n"
											   "by Ellen32G\n"
											   "Original OrgView by Studio Pixel";
constexpr const char* creditsText = "raylib\n"
									"miniaudio\n"
									"Dear ImGui\n"
									"nativefiledialog-extended\n"
									"organya.h\n"
									"pxtone";

static bool aboutDialogShown = false;
static float s16tof32 = 1.0 / 32767.0;
static volatile uint64_t write = 0;

static void audio_callback(struct ma_device* device, void* out, const void* in, ma_uint32 len)
{
	ma_mutex_lock(&mutex);
	if (loadedSong) {
		if (currentPlaylist && currentPlaylist->valid())
			currentPlaylist->callback(out, len);
		else if (currentContext != nullptr)
			currentContext->callback(out, len);
	} else {
		memset(out, 0, len);
	}
	ma_mutex_unlock(&mutex);

	short* samples = (short*)out;
	for (size_t i = 0; i < len; i++) {
		float mono = 0.5f * ((samples[i * 2] * s16tof32) + (samples[i * 2 + 1] * s16tof32));
		visualBuffer[write & (ORGANYA_VIEW_SIZE - 1)] = mono;
		write += 1;
	}
}

static constexpr int SHORTCUT_LOAD = (ImGuiMod_Alt | ImGuiKey_L);
static constexpr int SHORTCUT_CONTROL_MENU = (ImGuiMod_Alt | ImGuiKey_C);
static constexpr int SHORTCUT_VOLUME = (ImGuiMod_Alt | ImGuiKey_V);
static constexpr int SHORTCUT_SETTINGS = (ImGuiMod_Alt | ImGuiKey_S);
static constexpr int SHORTCUT_ABOUT = (ImGuiMod_Alt | ImGuiKey_A);

static constexpr int SHORTCUT_PLAYPAUSE = ImGuiKey_Space;
static constexpr int SHORTCUT_REWIND = (ImGuiMod_Ctrl | ImGuiKey_R);
static constexpr int SHORTCUT_NEXT_TRACK = (ImGuiMod_Ctrl | ImGuiKey_F);
static constexpr int SHORTCUT_PREV_TRACK = (ImGuiMod_Ctrl | ImGuiKey_D);

static void DrawUnderlineUnderFirstCharacter(const char* c)
{
	ImVec2 min = ImGui::GetItemRectMin();
	ImVec2 max = ImGui::GetItemRectMax();
	max.y = min.y = max.y - 2;
	ImGuiStyle& style = ImGui::GetStyle();
	min.x += style.FramePadding.x * 2;
	max.x = min.x + ImGui::CalcTextSize(c).x;

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->Flags &= ~ImDrawListFlags_AntiAliasedLines;
	drawList->AddLine(min, max, ImGui::GetColorU32(ImGuiCol_Text), 1.0f);
	drawList->Flags |= ImDrawListFlags_AntiAliasedLines;
}

static void handleImGuiShortcuts(bool& open_controls, bool& open_volume, bool& open_settings)
{
	// Shortcuts
	if (ImGui::Shortcut(SHORTCUT_LOAD, ImGuiInputFlags_RouteGlobal) && !isInFileSelection) {
		fileSelectionFuture = std::async(std::launch::async, handleFileSelection);
		isInFileSelection = true;
	}
	if (ImGui::Shortcut(SHORTCUT_VOLUME, ImGuiInputFlags_RouteGlobal))
		open_volume = true;
	if (ImGui::Shortcut(SHORTCUT_CONTROL_MENU, ImGuiInputFlags_RouteGlobal))
		open_controls = true;
	if (ImGui::Shortcut(SHORTCUT_SETTINGS, ImGuiInputFlags_RouteGlobal))
		open_settings = true;
	if (ImGui::Shortcut(SHORTCUT_ABOUT, ImGuiInputFlags_RouteGlobal))
		aboutDialogShown = !aboutDialogShown;

	if (ImGui::Shortcut(SHORTCUT_PLAYPAUSE, ImGuiInputFlags_RouteGlobal)) {
		currentContext->isPaused() ? currentContext->play() : currentContext->pause();
	}
	if (ImGui::Shortcut(SHORTCUT_REWIND, ImGuiInputFlags_RouteGlobal)) {
		if (currentPlaylist->valid())
			currentPlaylist->setCurrentTrackPosition(0.0);
		else
			currentContext->seek(0.0);
	}
	if (ImGui::Shortcut(SHORTCUT_NEXT_TRACK, ImGuiInputFlags_RouteGlobal) && currentPlaylist->valid() && !currentPlaylist->ended())
		updatePlaylist(1);
	if (ImGui::Shortcut(SHORTCUT_PREV_TRACK, ImGuiInputFlags_RouteGlobal) && currentPlaylist->valid() && !currentPlaylist->ended())
		updatePlaylist(-1);
}

static void handleImGuiInterface(bool& open_controls, bool& open_volume)
{
	bool check = currentContext.get() != nullptr;
	if (currentPlaylist && currentPlaylist->valid())
		check = !currentPlaylist->ended();

	rlImGuiBegin();

	static bool open_settings = false;

	handleImGuiShortcuts(open_controls, open_volume, open_settings);

	if (ImGui::BeginMainMenuBar()) {
		if (ImGui::MenuItem("Load") && !isInFileSelection) {
			fileSelectionFuture = std::async(std::launch::async, handleFileSelection);
			isInFileSelection = true;
		}
		DrawUnderlineUnderFirstCharacter("L");
		check = loadedSong;
		if (currentPlaylist && currentPlaylist->valid())
			check = !currentPlaylist->ended();
		if (check) {
			if (open_controls) {
				ImGui::OpenPopup("Controls");
				open_controls = false;
			}
			if (open_volume) {
				ImGui::OpenPopup("Volume");
				open_volume = false;
			}
			if (ImGui::BeginMenu("Controls")) {
				if (ImGui::MenuItem("Rewind", "Ctrl+R")) {
					if (currentPlaylist->valid())
						currentPlaylist->setCurrentTrackPosition(0.0);
					else
						currentContext->seek(0.0);
				}
				ImGui::SetItemDefaultFocus();
				ImGui::PushID("TogglePlayback");
				if (currentContext->isPaused()) {
					if (ImGui::MenuItem("Play", "Space")) {
						currentContext->play();
					}
				} else {
					if (ImGui::MenuItem("Pause", "Space")) {
						currentContext->pause();
					}
				}

				ImGui::PopID();
				if (currentPlaylist && currentPlaylist->valid() && !currentPlaylist->ended()) {
					if (ImGui::MenuItem("Prev", "Ctrl+D")) {
						updatePlaylist(-1);
					}
					if (ImGui::MenuItem("Next", "Ctrl+F")) {
						updatePlaylist(1);
					}
				}
				ImGui::EndMenu();
			}
			DrawUnderlineUnderFirstCharacter("C");
			if (ImGui::BeginMenu("Volume")) {
				DrawUnderlineUnderFirstCharacter("L");
				ImGui::SliderInt("##vol", &volume, 0, 100);
				ImGui::SetItemDefaultFocus();
				ImGui::EndMenu();
			}
			DrawUnderlineUnderFirstCharacter("V");
		}
		if (open_settings) {
			ImGui::OpenPopup("Settings");
			open_settings = false;
		}
		if (ImGui::BeginMenu("Settings")) {
			if (ImGui::Checkbox("Shuffle", &conf.shuffle)) {
				if (currentPlaylist && currentPlaylist->valid() && !currentPlaylist->ended())
					currentPlaylist->setShuffle(conf.shuffle);
			}
			ImGui::Checkbox("Waveform", &conf.oscilloscope);
			ImGui::Checkbox("Ripple", &conf.ripple);
			ImGui::EndMenu();
		}
		DrawUnderlineUnderFirstCharacter("S");
		if (ImGui::MenuItem("About")) {
			aboutDialogShown = true;
		}
		DrawUnderlineUnderFirstCharacter("A");
		ImGui::EndMainMenuBar();
	}

	if (aboutDialogShown) {
		ImGui::OpenPopup("About");
		// aboutDialogShown = false;
	}

	if (ImGui::BeginPopupModal("About", &aboutDialogShown, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
		ImGui::Text(aboutText);
		ImGui::SeparatorText("Libraries");
		ImGui::Text(creditsText);
		ImGui::SetItemDefaultFocus();

		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_Border, rlImGuiColors::Convert(PXTONE_DARK_BLUE));
		if (ImGui::Button("OK", ImVec2(-FLT_MIN, 0.0f))) {
			ImGui::CloseCurrentPopup();
			aboutDialogShown = false;
		}
		ImGui::PopStyleColor();
		ImGui::PopStyleVar();

		ImGui::EndPopup();
	}

	rlImGuiEnd();
}

static void drawWaveform(uint64_t trig)
{
	if (!conf.oscilloscope)
		return;

	static float view[ORGANYA_DRAW_SIZE];

	int cols = SCREEN_WIDTH;
	static Vector2 pts[SCREEN_WIDTH * 2 + 1];
	int n = 0;
	const float centerY = SCREEN_HEIGHT / 2.0;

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
}

#define ORGANYA_RIPPLE_DIV	16.0f
#define ORGANYA_RIPPLE_SNAP 0.25f

static float snap(float value, float step)
{
	if (step == 0.0f)
		return value;
	return std::round(value / step) * step;
}

static void drawRipple()
{
	if (!conf.ripple)
		return;

	float songDuration = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackLength() : currentContext->getSongDuration();
	float songPosition = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackPosition() : currentContext->getCurrentTime();
	if (songPosition <= 0.0f)
		return;

	float v = visualBuffer[ORGANYA_VIEW_SIZE / 2];
	Rectangle r = { 0, 0, SCREEN_WIDTH / ORGANYA_RIPPLE_DIV, SCREEN_HEIGHT };

	r.height = Clamp(((v + 1) * 0.5f) * SCREEN_HEIGHT, 0.0, SCREEN_HEIGHT);
	r.x = snap((songPosition / 44100.0f) * (currentContext->getBPM() / 60.0f), ORGANYA_RIPPLE_SNAP);
	r.x = fmod(r.x * r.width, SCREEN_WIDTH);
	r.y = SCREEN_HEIGHT - r.height;

	// Take a part of the background and use that
	Rectangle src = r;
	src.x += SCREEN_WIDTH / ORGANYA_RIPPLE_DIV / 2.0f;

	// TraceLog(LOG_INFO, "x %.2f y %.2f w %.2f h %.2f ", r.x, r.y, r.width, r.height);
	//  TraceLog(LOG_INFO, "x %.2f y %.2f w %.2f h %.2f ", src.x, src.y, src.width, src.height);

	DrawTexturePro(pic, src, r, { 0 }, 0.0, WHITE);
}

static void render(Rectangle seekRect, bool draggingSeekBar, uint64_t trig)
{
	bool check = currentContext.get() != nullptr;
	if (currentPlaylist && currentPlaylist->valid())
		check = !currentPlaylist->ended();
	float songDuration = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackLength() : currentContext->getSongDuration();
	float songPosition = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackPosition() : currentContext->getCurrentTime();

	ClearBackground(RAYWHITE);

	rlPushMatrix();

	// so we don't have to do this manually >:(
	rlTranslatef(0.0, SCREEN_HEIGHT_PADDING, 0.0);

	DrawTexturePro(pic, { 0, 0, (float)pic.width, (float)pic.height }, { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT }, { 0 }, 0, WHITE);
	drawRipple();

	BeginBlendMode(BLEND_SUBTRACT_COLORS);
	// draw waveform
	drawWaveform(trig);
	EndBlendMode();

	if (IsFontValid(fon)) {
		if (!songTitleWithPrefix.empty()) {
			DrawTextEx(fon, songTitleWithPrefix.c_str(), { 10 + 1, 10 + 1 }, 16, 0, BLUE);
			DrawTextEx(fon, songTitleWithPrefix.c_str(), { 10, 10 }, 16, 0, BLACK);
		}
		if (!playlistTitleWithPrefix.empty()) {
			DrawTextEx(fon, playlistTitleWithPrefix.c_str(), { 10 + 1, 10 + 1 + 16 }, 16, 0, BLUE);
			DrawTextEx(fon, playlistTitleWithPrefix.c_str(), { 10, 10 + 16 }, 16, 0, BLACK);
		}
	}

	// TODO new seek bar
	DrawTexture(progressPic, 0, SCREEN_HEIGHT, WHITE);

	seekRect.y -= SCREEN_HEIGHT_PADDING;
	if (check && songDuration > 0) {
		float fullWidth = seekRect.width;
		// DrawRectangleRec(seekRect, PXTONE_GREEN);
		// actual progress
		int progress = (songPosition / songDuration) * seekRect.width;
		Color color = PXTONE_GREEN;
		if (draggingSeekBar) {
			color = PXTONE_LIGHTER_GREEN;
			progress = GetMouseX();
			progress = Clamp(progress, 0, seekRect.width);
		}
		seekRect.width = progress;
		DrawRectangleRec(seekRect, color);
		// display loop point
		if (currentContext->getLoopPoint() > 0 && !currentPlaylist->valid()) {
			int pos = (currentContext->getLoopPoint() / songDuration) * fullWidth;
			DrawLine(seekRect.x + pos, seekRect.y, seekRect.x + pos, seekRect.y + seekRect.height, PXTONE_DARK_GREEN);
		}
	}

	rlPopMatrix();
}

static void update()
{
	static bool dragging = false;
	static bool open_controls = false;
	static bool open_volume = false;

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

	// Handle waveform setup code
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

	Rectangle musicPosRect = { 1, SCREEN_HEIGHT_PADDING + SCREEN_HEIGHT + 1, SCREEN_WIDTH - 2, PROGRESS_BAR_HEIGHT - 2 };
	float songDuration = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackLength() : currentContext->getSongDuration();
	float songPosition = currentPlaylist->valid() ? currentPlaylist->getCurrentTrackPosition() : currentContext->getCurrentTime();
	bool check = currentContext.get() != nullptr;
	if (currentPlaylist && currentPlaylist->valid())
		check = !currentPlaylist->ended();

	if (check && CheckCollisionPointRec(GetMousePosition(), musicPosRect)) {
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
			dragging = true;
	}
	if (check) {
		if (dragging && (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || IsMouseButtonUp(MOUSE_BUTTON_LEFT))) {
			dragging = false;

			float position = GetMouseX();
			position = (Clamp(position, 0, musicPosRect.width) / musicPosRect.width) * songDuration;
			currentPlaylist->valid() ? currentPlaylist->setCurrentTrackPosition(position) : currentContext->seek(position);
		}
	}

	BeginDrawing();
	render(musicPosRect, dragging, trig);
	handleImGuiInterface(open_controls, open_volume);
	EndDrawing();
}

int main(void)
{
	ma_device_config config;

	NFD_Init();

	// SetConfigFlags(FLAG_VSYNC_HINT);
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT + SCREEN_HEIGHT_PADDING + PROGRESS_BAR_HEIGHT, WINDOW_TITLE);

	conf.load("config.ini");
	SetDisplayPropertiesFromRaylib();

	auto iconMem = b::embed<"resources/icon.png">().vec();
	Image icon = LoadImageFromMemory(".png", iconMem.data(), iconMem.size());
	SetWindowIcon(icon);

	auto picMem = b::embed<"resources/background.png">().vec();
	defaultPic = LoadImageFromMemory(".png", picMem.data(), picMem.size());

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

	auto m = b::embed<"resources/progress.png">().vec();
	Image pImg = LoadImageFromMemory(".png", m.data(), m.size());
	progressPic = LoadTextureFromImage(pImg);
	UnloadImage(pImg);

	rlImGuiSetup(true);
	ImGuiStyle& style = ImGui::GetStyle();
	style.Colors[ImGuiCol_MenuBarBg] = rlImGuiColors::Convert(PXTONE_GRAY);
	style.Colors[ImGuiCol_PopupBg] = rlImGuiColors::Convert(PXTONE_GRAY);
	style.Colors[ImGuiCol_Text] = rlImGuiColors::Convert(PXTONE_TEXT);
	style.Colors[ImGuiCol_TextDisabled] = rlImGuiColors::Convert(PXTONE_AS_LIGHT_AS_THE_SUN_ITSELF_GRAY);
	style.Colors[ImGuiCol_Header] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_HeaderHovered] = rlImGuiColors::Convert(PXTONE_LIGHT_GRAY);
	style.Colors[ImGuiCol_HeaderActive] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_Button] = rlImGuiColors::Convert(PXTONE_LIGHT_GRAY);
	style.Colors[ImGuiCol_ButtonHovered] = rlImGuiColors::Convert(PXTONE_AS_LIGHT_AS_THE_SUN_ITSELF_GRAY);
	style.Colors[ImGuiCol_ButtonActive] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_Border] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_TitleBg] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_TitleBgActive] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_FrameBg] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_FrameBgActive] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_FrameBgHovered] = rlImGuiColors::Convert(PXTONE_DARK_BLUE);
	style.Colors[ImGuiCol_SliderGrab] = rlImGuiColors::Convert(PXTONE_GREEN);
	style.Colors[ImGuiCol_SliderGrabActive] = rlImGuiColors::Convert(PXTONE_GREEN);
	style.Colors[ImGuiCol_CheckMark] = rlImGuiColors::Convert(PXTONE_AS_LIGHT_AS_THE_SUN_ITSELF_GRAY);
	ImGui::GetIO().IniFilename = NULL;

	SetTargetFPS(60);

	while (!WindowShouldClose()) {
		update();
	}

	rlImGuiShutdown();
	if (IsFontValid(fon))
		UnloadFont(fon);
	UnloadImage(icon);
	UnloadImage(defaultPic);
	UnloadTexture(pic);
	UnloadTexture(progressPic);
	// CloseAudioDevice();
	ma_mutex_uninit(&mutex);
	ma_device_uninit(&device);
	NFD_Quit();
	CloseWindow();

	conf.save();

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
