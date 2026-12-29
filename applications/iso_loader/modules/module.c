/* DreamShell ##version##

   module.c - ISO Loader app module
   Copyright (C) 2011 Superdefault
   Copyright (C) 2011-2026 SWAT

*/

#include <ds.h>
#include <isoldr.h>
#include <vmu.h>
#include <ffmpeg.h>

#include <stdbool.h>
#include <kos/md5.h>
#include <dc/flashrom.h>
#include <naomi/cart.h>

#include "app_utils.h"
#include "app_module.h"

DEFAULT_MODULE_EXPORTS(app_iso_loader);

#define SCREENSHOT_HOTKEY (CONT_START | CONT_A | CONT_B)
#define ALT_BOOT_FILE "2ND_READ.BIN"
#define FFMPEG_MODULES_COUNT 1
#define AUDIO_FADE_STEPS 10
#define AUDIO_FADE_STEP_MS 30
#define COVER_DISPLAY_MS 1000
#define GAME_TITLE_LEN 128
#define COVER_DISPLAY_STEP_MS 50

static const char *ffmpeg_module_names[FFMPEG_MODULES_COUNT] = {
	// "bzip2",
	// "mpg123",
	"ffmpeg"
};

static void getWidgetAbsolutePosition(GUI_Widget *widget, int *x, int *y, int *w, int *h) {
	SDL_Rect area = GUI_WidgetGetArea(widget);
	*x = area.x;
	*y = area.y;
	*w = area.w;
	*h = area.h;
	widget = (GUI_Widget*)GUI_WidgetGetParent((GUI_Object*)widget);
	while (widget) {
		area = GUI_WidgetGetArea(widget);
		*x += area.x;
		*y += area.y;
		widget = (GUI_Widget*)GUI_WidgetGetParent((GUI_Object*)widget);
	}
}

static struct {

	App_t *app;
	isoldr_info_t *isoldr;
	char filename[NAME_MAX];
	uint8 md5[16];
	uint8 boot_sector[2048];
	int image_type;
	int sector_size;

	bool have_args;

	GUI_Widget *pages;

	GUI_Widget *filebrowser;
	int current_item;
	int current_item_dir;
	GUI_Surface *item_norm;
	GUI_Surface *item_focus;
	GUI_Surface *item_selected;

	GUI_Widget *extensions;
	GUI_Widget *link;
	GUI_Widget *settings;
	GUI_Widget *games;

	GUI_Widget *btn_run;
	GUI_Widget *run_pane;

	GUI_Widget *preset;
	GUI_Widget *preset_status;
	GUI_Widget *input_map_btn;

	GUI_Widget *dma;
	GUI_Widget *cdda;
	GUI_Widget *cdda_mode[6];
	GUI_Widget *cdda_mode_src[2];
	GUI_Widget *cdda_mode_dst[3];
	GUI_Widget *cdda_mode_pos[2];
	GUI_Widget *cdda_mode_ch[2];
	GUI_Widget *cdda_shift;
	GUI_Widget *irq;
	GUI_Widget *low;
	GUI_Widget *heap[20];
	GUI_Widget *heap_memory_text;
	GUI_Widget *fastboot;
	GUI_Widget *async[10];
	GUI_Widget *async_label;
	GUI_Widget *vmu_disabled;
	GUI_Widget *vmu_number;
	GUI_Widget *vmu_shared;
	GUI_Widget *vmu_priv;
	GUI_Widget *vmu_priv_1mb;
	GUI_Widget *screenshot;
	GUI_Widget *alt_boot;
	GUI_Widget *alt_read;
	GUI_Widget *use_gpio;
	GUI_Widget *region_chk[5];
	GUI_Widget *test_mode;

	GUI_Widget *device;
	GUI_Widget *fw_browser;
	GUI_Widget *os_chk[4];

	GUI_Widget *options_switch[5];
	GUI_Widget *boot_mode_chk[3];
	GUI_Widget *memory_chk[16];
	GUI_Widget *memory_text;

	int current_dev;
	GUI_Widget  *btn_dev[APP_DEVICE_COUNT];
	GUI_Surface *btn_dev_norm[APP_DEVICE_COUNT];
	GUI_Surface *btn_dev_over[APP_DEVICE_COUNT];

	GUI_Surface *default_cover;
	GUI_Surface *current_cover;
	GUI_Widget *cover_widget;
	GUI_Widget *title;
	GUI_Widget *title2;
	GUI_Widget *options_panel;

	GUI_Widget *icosizebtn[5];
	GUI_Widget *icoformatbtn[2];
	GUI_Widget *wlnkico;
	GUI_Surface *slnkico;
	GUI_Surface *stdico;
	char cover_src_path[NAME_MAX];

	GUI_Widget *linktext;
	GUI_Widget *btn_hidetext;
	GUI_Widget *save_link_btn;
	GUI_Widget *save_link_txt;
	GUI_Widget *rotate180;

	GUI_Widget *wpa[2];
	GUI_Widget *wpv[2];

	uint32_t pa[2];
	uint32_t pv[2];

	bool ffmpeg_modules_loaded;
	kthread_t *ffmpeg_thd;
	Module_t *ffmpeg_modules[FFMPEG_MODULES_COUNT];
	int (*ffplay)(const char *file, ffplay_params_t *params);
	void (*ffplay_shutdown)(void);
	void (*ffplay_toggle_pause)(void);
	int (*ffplay_is_playing)(void);
	int (*ffplay_is_paused)(void);
	void (*ffplay_set_volume)(int vol);

	kthread_t *select_thd;
	mutex_t select_mutex;
	condvar_t select_cond;
	char select_filename[NAME_MAX];
	volatile uint32_t select_id;
	volatile int select_new;
	volatile int thd_running;

} self;

void isoLoader_DefaultPreset();
void isoLoader_RemovePreset(GUI_Widget *widget);
int isoLoader_LoadPreset(GUI_Widget *widget);
int isoLoader_SavePreset(GUI_Widget *widget);
static void setIcon(int size);
static int getIconSizeFromWidget(GUI_Widget *widget);
static int getCurrentIconSize(void);
static int isCoverPvrSource(void);
static int getCoverSourceWidth(void);
static int canUsePvrFormat(void);
static void updateIconFormatState(void);
static int copyCoverPvr(const char *dest);
static void saveShortcutIcon(const char *name, const char *subdir);

static char *relativeFilename(char *filename) {
	static char filepath[NAME_MAX];
	makeGameRelativePath(filepath, sizeof(filepath), GUI_FileManagerGetPath(self.filebrowser), self.filename, filename);
	return filepath;
}

static int ffplayIsActive(void) {
	if(!self.ffplay_shutdown) {
		return 0;
	}
	if(self.ffplay_is_playing && self.ffplay_is_playing()) {
		return 1;
	}
	if(self.ffplay_is_paused && self.ffplay_is_paused()) {
		return 1;
	}
	return 0;
}

static void stopFFplayPlayback(void) {
	if(!ffplayIsActive()) {
		return;
	}
	self.ffplay_shutdown();
	thd_sleep(50);
}

static void clearFFplayExports(void) {
	self.ffplay = NULL;
	self.ffplay_shutdown = NULL;
	self.ffplay_toggle_pause = NULL;
	self.ffplay_is_playing = NULL;
	self.ffplay_is_paused = NULL;
	self.ffplay_set_volume = NULL;
}

void isoLoader_Rotate_Image(GUI_Widget *widget) {
	(void)widget;
	setIcon(getCurrentIconSize());
	updateIconFormatState();
}

void FFplayTogglePlayback(GUI_Widget *widget) {
	if(!ffplayIsActive()) {
		return;
	}
	else if(widget != self.games && !self.ffplay_is_paused()) {
		self.ffplay_toggle_pause();
	}
	else if(widget == self.games && self.ffplay_is_paused()) {
		self.ffplay_toggle_pause();
	}
}

void isoLoader_ShowPage(GUI_Widget *widget) {

	GUI_WidgetSetEnabled(self.link, 1);
	GUI_WidgetSetEnabled(self.extensions, 1);
	GUI_WidgetSetEnabled(self.settings, 1);
	GUI_WidgetSetEnabled(self.games, 1);

	if (widget == self.games) {
		GUI_CardStackShowIndex(self.pages, 0);
		GUI_WidgetSetEnabled(self.games, 0);
	} else if(widget == self.settings) {
		GUI_LabelSetText(self.preset_status, " ");
		GUI_CardStackShowIndex(self.pages, 1);
		GUI_WidgetSetEnabled(self.settings, 0);
	} else if(widget == self.extensions) {
		GUI_CardStackShowIndex(self.pages, 2);
		GUI_WidgetSetEnabled(self.extensions, 0);
	} else if(widget == self.link) {
		GUI_CardStackShowIndex(self.pages, 3);
		GUI_WidgetSetEnabled(self.link, 0);
	}

	GUI_WidgetMarkChanged(self.run_pane);
}

void isoLoader_ShowSettings(GUI_Widget *widget) {
	FFplayTogglePlayback(widget);
	ScreenFadeOutEx("Settings", 1);
	isoLoader_ShowPage(widget);
	ScreenFadeIn();
	FFplayTogglePlayback(widget);
}

void isoLoader_ShowExtensions(GUI_Widget *widget) {
	FFplayTogglePlayback(widget);
	ScreenFadeOutEx("Extensions", 1);
	isoLoader_ShowPage(widget);
	ScreenFadeIn();
	FFplayTogglePlayback(widget);
}

void isoLoader_ShowGames(GUI_Widget *widget) {
	if (GUI_WidgetGetState(self.preset)) {
		ScreenFadeOutEx("Saving...", 1);
	} else {
		ScreenFadeOutEx("Games", 1);
	}
	isoLoader_SavePreset(NULL);
	isoLoader_ShowPage(widget);
	ScreenFadeIn();

	if(self.ffplay && ffplayIsActive()) {
		thd_sleep(250);
		FFplayTogglePlayback(widget);
	}
}

static void check_link_file(void) {
	char save_file[NAME_MAX];
	char scripts_dir[NAME_MAX];
	const char *home = getenv("HOME");

	if(home == NULL || home[0] == '\0')
		return;

	snprintf(scripts_dir, sizeof(scripts_dir), "%s/shortcuts/scripts", home);
	snprintf(save_file, NAME_MAX, "%s/%s.dsc", scripts_dir, GUI_TextEntryGetText(self.linktext));

	if(FileExists(save_file)) {
		GUI_LabelSetText(self.save_link_txt, "rewrite shortcut");
	} else {
		GUI_LabelSetText(self.save_link_txt, "create shortcut");
	}

	GUI_WidgetMarkChanged(self.save_link_btn);
}

void isoLoader_ShowLink(GUI_Widget *widget) {

	FFplayTogglePlayback(widget);
	ScreenFadeOutEx("Shortcut", 1);

	GUI_WidgetSetState(self.rotate180, 0);
	GUI_WidgetSetState(self.btn_hidetext, strcasecmp(GetMainAppName(), DS_DEFAULT_APP_NAME) ? 0 : 1);

	const char *title1 = GUI_LabelGetText(self.title);
	const char *title2 = GUI_LabelGetText(self.title2);
	char full_title[128];

	if(title2 != NULL && title2[0] != ' ' && title2[0] != '\0') {
		snprintf(full_title, sizeof(full_title), "%s %s", title1, title2);
	}
	else {
		strncpy(full_title, title1, sizeof(full_title) - 1);
		full_title[sizeof(full_title) - 1] = '\0';
	}

	GUI_TextEntrySetText(self.linktext, trim_spaces2(full_title));
	check_link_file();

	isoLoader_ShowPage(widget);
	isoLoader_toggleIconSize(self.icosizebtn[2]);
	isoLoader_toggleIconFormat(self.icoformatbtn[0]);
	updateIconFormatState();
	isoLoader_toggleHideName(self.btn_hidetext);
	ScreenFadeIn();
}


/* Set the active volume in the menu */
static void highliteDevice() {
	
	int dev = getDeviceType(GUI_FileManagerGetPath(self.filebrowser));
	
	if(dev > -1 && dev != self.current_dev) {
		
		if(self.current_dev > -1) {
			GUI_ButtonSetNormalImage(self.btn_dev[self.current_dev], self.btn_dev_norm[self.current_dev]);
		}
		
		GUI_ButtonSetNormalImage(self.btn_dev[dev], self.btn_dev_over[dev]);
		self.current_dev = dev;
	}
}


static void get_md5_hash(const char *mountpoint) {
	
	file_t fd;
	fd = fs_iso_first_file(mountpoint);
	
	if(fd != FILEHND_INVALID) {

		if(fs_ioctl(fd, ISOFS_IOCTL_GET_BOOT_SECTOR_DATA, (int) self.boot_sector) < 0) {
			memset(self.md5, 0, sizeof(self.md5));
			memset(self.boot_sector, 0, sizeof(self.boot_sector));
		} else {
			kos_md5(self.boot_sector, sizeof(self.boot_sector), self.md5);
		}
		
		/* Also get image type and sector size */
		if(fs_ioctl(fd, ISOFS_IOCTL_GET_IMAGE_TYPE, (int) &self.image_type) < 0) {
			ds_printf("%s: Can't get image type\n", lib_get_name());
		}
		
		if(fs_ioctl(fd, ISOFS_IOCTL_GET_DATA_TRACK_SECTOR_SIZE, (int) &self.sector_size) < 0) {
			ds_printf("%s: Can't get sector size\n", lib_get_name());
		}
		
		fs_close(fd);
	}
}

static void setTitle(const char *text) {

	const size_t line_size = 22;
	char lines[2][line_size + 1];
	char *p = &lines[0][line_size - 1];
	int len = strlen(text);

	memset(&lines[0][0], 0, sizeof(lines));

	if(len > line_size) {
		len = line_size;
		strncpy(lines[0], text, len);

		while(*p-- != ' ') {
			if(--len == 0) {
				len = line_size;
				break;
			}
		}
		lines[0][len] = '\0';
		strncpy(lines[1], text + len, line_size);
	}
	else {
		strncpy(lines[0], text, len);
		lines[1][0] = ' ';
	}
	GUI_LabelSetText(self.title, lines[0]);
	GUI_LabelSetText(self.title2, lines[1]);

	vmu_draw_string(text);
}

static void showROMInfo(const char *path) {
	char noext[128];
	char title[128];
	file_t fd;
	naomi_cart_header_t cart_hdr;

	memset(self.md5, 0, sizeof(self.md5));

	fd = fs_open(path, O_RDONLY);
	if(fd == FILEHND_INVALID) {
		setTitle("Invalid file");
		return;
	}

	if(isoldr_naomi_read_header(fd, &cart_hdr) < 0) {
		fs_close(fd);
		setTitle("Invalid ROM format");
		return;
	}
	fs_close(fd);

	memset(title, 0, sizeof(title));
	memset(noext, 0, sizeof(noext));

	strncpy(noext, (!strchr(self.filename, '/')) ? self.filename : (strchr(self.filename, '/')+1), sizeof(noext));
	strcpy(noext, strtok(noext, "."));

	int preferred_region = -1;

	for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.region_chk[i])) {
			preferred_region = i;
			break;
		}
	}

	if(preferred_region > -1 && cart_hdr.regional_name[preferred_region][0] != 0) {
		trim_spaces(cart_hdr.regional_name[preferred_region], title, 32);
	}
	/* Try US regional name first */
	else if(cart_hdr.regional_name[NAOMI_REGION_USA][0] != 0) {
		trim_spaces(cart_hdr.regional_name[NAOMI_REGION_USA], title, 32);
	}
	/* Then try Japan regional name */
	else if(cart_hdr.regional_name[NAOMI_REGION_JAPAN][0] != 0) {
		trim_spaces(cart_hdr.regional_name[NAOMI_REGION_JAPAN], title, 32);
	}
	else {
		/* Otherwise use first non-empty regional name */
		for(int i = 0; i < 8; i++) {
			if(cart_hdr.regional_name[i][0] != 0) {
				trim_spaces(cart_hdr.regional_name[i], title, 32);
				break;
			}
		}
	}

	if(strlen(title) > 0) {
		setTitle(title);
	}
	else {
		setTitle(noext);
	}

	self.image_type = IMAGE_TYPE_ROM_NAOMI;
	self.sector_size = 4;

	kos_md5((uint8 *)&cart_hdr, sizeof(cart_hdr), self.md5);
	memset(self.boot_sector, 0, sizeof(self.boot_sector));
}

/* Try to get cover image from ISO */
static void showCover() {

	GUI_Surface *s = NULL;
	char path[NAME_MAX];
	char noext[128];
	char title[128];
	ipbin_meta_t *ipbin;
	int use_cover = 0;
	int is_dni = 0;
	const char *ext;

	setTitle("Loading...");
	snprintf(path, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);

	ext = strrchr(self.filename, '.');
	is_dni = (ext != NULL && !strcasecmp(ext, ".dni"));

	if(!is_dni) {
		if(fs_iso_mount("/isocover", path)) {
			setTitle("None");
			GUI_PanelSetBackground(self.cover_widget, self.default_cover);
			self.current_cover = self.default_cover;
			self.cover_src_path[0] = '\0';
			return;
		}
	}

	memset(title, 0, sizeof(title));
	memset(noext, 0, sizeof(noext));

	strncpy(noext, (!strchr(self.filename, '/')) ? self.filename : (strchr(self.filename, '/')+1), sizeof(noext));
	strcpy(noext, strtok(noext, "."));

	if(is_dni) {
		showROMInfo(path);
	}
	else {
		get_md5_hash("/isocover");
		ipbin = (ipbin_meta_t *)self.boot_sector;
		trim_spaces(ipbin->title, title, sizeof(ipbin->title));

		if(strlen(title) > 0) {
			setTitle(title);
		}
		else {
			setTitle(noext);
		}
	}

	if (strchr(self.filename, '/')) {
		snprintf(path, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);
		char *c = strrchr(path, '/');
		strcpy(c+1, "cover.png");

		if(FileExists(path)) {
			use_cover = 1;
		}
		else {
			strcpy(c+1, "cover.jpg");
			if(FileExists(path)) {
				use_cover = 1;
			}
			else {
				strcpy(c+1, "cover.pvr");
				if(FileExists(path)) {
					use_cover = 1;
				}
			}
		}
	}
	else {
		snprintf(path, NAME_MAX, "%s/apps/iso_loader/covers/%s.png", getenv("PATH"), noext);
		if(FileExists(path)) {
			use_cover = 1;
		}
		else {
			snprintf(path, NAME_MAX, "%s/apps/iso_loader/covers/%s.jpg", getenv("PATH"), noext);
			if(FileExists(path)) {
				use_cover = 1;
			}
			else {
				snprintf(path, NAME_MAX, "%s/apps/iso_loader/covers/%s.pvr", getenv("PATH"), noext);
				if(FileExists(path)) {
					use_cover = 1;
				}
			}
		}
	}

	if(!use_cover && !is_dni) {
		memset(path, 0, sizeof(path));
		strcpy(path, "/isocover/0GDTEX.PVR");
		if (FileExists(path)) {
			use_cover = 1;
		}
	}

	if (use_cover) {
		strncpy(self.cover_src_path, path, sizeof(self.cover_src_path));
		self.cover_src_path[sizeof(self.cover_src_path) - 1] = '\0';
		s = GUI_SurfaceLoad(path);
	}
	else {
		self.cover_src_path[0] = '\0';
	}

	if(!is_dni) {
		fs_iso_unmount("/isocover");
	}

	if(s != NULL) {
		GUI_PanelSetBackground(self.cover_widget, s);
		GUI_ObjectDecRef((GUI_Object *) s);
		self.current_cover = s;
	}
	else if(self.current_cover != self.default_cover) {
		GUI_PanelSetBackground(self.cover_widget, self.default_cover);
		self.current_cover = self.default_cover;
		self.cover_src_path[0] = '\0';
	}
}

static int getIconSizeFromWidget(GUI_Widget *widget) {
	const char *name = GUI_ObjectGetName((GUI_Object *)widget);

	if(!name) {
		return 128;
	}
	if(!strncmp(name, "32x32", 5)) {
		return 32;
	}
	if(!strncmp(name, "64x64", 5)) {
		return 64;
	}
	if(!strncmp(name, "128x128", 7)) {
		return 128;
	}
	if(!strncmp(name, "256x256", 7)) {
		return 256;
	}
	if(!strncmp(name, "512x512", 7)) {
		return 512;
	}

	return 128;
}

static int isCoverPvrSource(void) {
	const char *ext;

	if(self.current_cover == self.default_cover || self.cover_src_path[0] == '\0') {
		return 0;
	}

	ext = strrchr(self.cover_src_path, '.');

	if(!ext || strcasecmp(ext, ".pvr")) {
		return 0;
	}

	return 1;
}

static int getCoverSourceWidth(void) {
	if(self.current_cover == self.default_cover) {
		return 0;
	}

	return GUI_SurfaceGetWidth(self.current_cover);
}

static int getCurrentIconSize(void) {
	int i;

	for(i = 0; i < 5; i++) {
		if(GUI_WidgetGetState(self.icosizebtn[i])) {
			return getIconSizeFromWidget(self.icosizebtn[i]);
		}
	}

	return 128;
}

static int canUsePvrFormat(void) {
	int source_w;

	if(!isCoverPvrSource() || GUI_WidgetGetState(self.rotate180)) {
		return 0;
	}

	source_w = getCoverSourceWidth();
	if(source_w < 1) {
		return 0;
	}

	return getCurrentIconSize() == source_w;
}

static void updateIconFormatState(void) {
	int can_pvr = canUsePvrFormat();

	if(self.icoformatbtn[1] == NULL) {
		return;
	}

	GUI_WidgetSetEnabled(self.icoformatbtn[1], can_pvr ? 1 : 0);

	if(!can_pvr && GUI_WidgetGetState(self.icoformatbtn[1])) {
		GUI_WidgetSetState(self.icoformatbtn[1], 0);
		GUI_WidgetSetState(self.icoformatbtn[0], 1);
	}

	GUI_WidgetMarkChanged(self.pages);
}

static int copyCoverPvr(const char *dest) {
	char iso_path[NAME_MAX];
	int mounted = 0;

	if(!strncasecmp(self.cover_src_path, "/isocover/", 10)) {
		snprintf(iso_path, NAME_MAX, "%s/%s",
			GUI_FileManagerGetPath(self.filebrowser), self.filename);
		if(fs_iso_mount("/isocover", iso_path)) {
			return 0;
		}
		mounted = 1;
	}

	if(!FileExists(self.cover_src_path)) {
		if(mounted) {
			fs_iso_unmount("/isocover");
		}
		return 0;
	}

	if(!CopyFile(self.cover_src_path, dest, 0)) {
		if(mounted) {
			fs_iso_unmount("/isocover");
		}
		return 0;
	}

	if(mounted) {
		fs_iso_unmount("/isocover");
	}

	return 1;
}

static void saveShortcutIcon(const char *name, const char *subdir) {
	char png_file[NAME_MAX];
	char pvr_file[NAME_MAX];
	int use_pvr = GUI_WidgetGetState(self.icoformatbtn[1]);

	snprintf(png_file, NAME_MAX, "%s/%s.png", subdir, name);
	snprintf(pvr_file, NAME_MAX, "%s/%s.pvr", subdir, name);

	if(FileExists(png_file)) {
		fs_unlink(png_file);
	}
	if(FileExists(pvr_file)) {
		fs_unlink(pvr_file);
	}

	if(use_pvr && canUsePvrFormat()) {
		if(copyCoverPvr(pvr_file)) {
			return;
		}
		ds_printf("DS_ERROR: Can't save shortcut icon as PVR\n");
	}

	GUI_SurfaceSavePNG(self.slnkico, png_file);
}

void isoLoader_MakeShortcut(GUI_Widget *widget) {
	(void)widget;
	FILE *fd;
	char *env = getenv("PATH");
	char save_file[NAME_MAX];
	char subdir[NAME_MAX];
	char cmd[NAME_MAX * 2];
	const char *home;
	const char *tmpval;
	int i;

	StopCDDATrack();
	stopFFplayPlayback();
	home = getenv("HOME");

	if(home == NULL || home[0] == '\0')
		return;

	snprintf(subdir, sizeof(subdir), "%s/shortcuts/scripts", home);
	snprintf(save_file, NAME_MAX, "%s/%s.dsc", subdir, GUI_TextEntryGetText(self.linktext));

	fd = fopen(save_file, "w");

	if(!fd) {
		ds_printf("DS_ERROR: Can't save shortcut\n");
		return;
	}

	fprintf(fd, "module -o -f %s/modules/minilzo.klf\n", env);
	fprintf(fd, "module -o -f %s/modules/isofs.klf\n", env);
	fprintf(fd, "module -o -f %s/modules/isoldr.klf\n", env);

	strcpy(cmd, "isoldr");
	strcat(cmd, GUI_WidgetGetState(self.fastboot) ? " -s" : " -i" );

	if(GUI_WidgetGetState(self.dma)) {
		strcat(cmd, " -a");
	}
	if(GUI_WidgetGetState(self.alt_read)) {
		strcat(cmd, " -y");
	}
	if(GUI_WidgetGetState(self.irq)) {
		strcat(cmd, " -q");
	}
	if(GUI_WidgetGetState(self.low)) {
		strcat(cmd, " -l");
	}

	for(i = 0; i < sizeof(self.async) >> 2; i++) {
		if(GUI_WidgetGetState(self.async[i])) {
			if(i) {
				char async[8];
				int val = atoi(GUI_LabelGetText(GUI_ButtonGetCaption(self.async[i])));
				snprintf(async, sizeof(async), " -e %d", val);
				strcat(cmd, async);
			}
			break;
		}
	}

	tmpval = GUI_TextEntryGetText(self.device);

	if(strncmp(tmpval, "auto", 4) != 0) {
		strcat(cmd, " -d ");
		strcat(cmd, tmpval);
	}

	for(i = 0; self.memory_chk[i]; i++) {
		if(GUI_WidgetGetState(self.memory_chk[i])) {
			tmpval = GUI_ObjectGetName((GUI_Object *)self.memory_chk[i]);
			
			if(strlen(tmpval) < 8) {
				char text[24];
				memset(text, 0, sizeof(text));
				strncpy(text, tmpval, 10);
				tmpval = strncat(text, GUI_TextEntryGetText(self.memory_text), 10);
			}
			strcat(cmd, " -x ");
			strcat(cmd, tmpval);
			break;
		}
	}

	char fpath[NAME_MAX];
	sprintf(fpath, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);

	strcat(cmd, " -f ");
	strcat(cmd, fix_spaces(fpath));

	for(i = 0; i < sizeof(self.boot_mode_chk) >> 2; i++) {
		if(i && GUI_WidgetGetState(self.boot_mode_chk[i])) {
			char boot_mode[8];
			sprintf(boot_mode, "%d", i);
			strcat(cmd, " -j ");
			strcat(cmd, boot_mode);
			break;
		}
	}

	for(i = 0; i < sizeof(self.os_chk) >> 2; i++) {
		if(i && GUI_WidgetGetState(self.os_chk[i])) {
			char os[8];
			sprintf(os, "%d", i);
			strcat(cmd, " -o ");
			strcat(cmd, os);
			break;
		}
	}

	char patchstr[24];
	for(i = 0; i < sizeof(self.pa) >> 2; ++i) {
		if(self.pa[i] & 0xffffff) {
			sprintf(patchstr," --pa%d 0x%s", i + 1, GUI_TextEntryGetText(self.wpa[i]));
			strcat(cmd, patchstr);
			sprintf(patchstr," --pv%d 0x%s", i + 1, GUI_TextEntryGetText(self.wpv[i]));
			strcat(cmd, patchstr);
		}
	}

	if(GUI_WidgetGetState(self.cdda)) {
		char cdda_mode[12];
		sprintf(cdda_mode, "0x%08lx", getModeCDDA());
		strcat(cmd, " -g ");
		strcat(cmd, cdda_mode);
	}

	for(int i = 0; i < sizeof(self.heap) >> 2; i++) {
		if(self.heap[i] && GUI_WidgetGetState(self.heap[i])) {
			if (i <= HEAP_MODE_MAPLE) {
				char mode[24];
				sprintf(mode, " -h %d", i);
				strcat(cmd, mode);
				break;
			} else {
				char *addr = (char* )GUI_ObjectGetName((GUI_Object *)self.heap[i]);
				if(strlen(addr) < 8) {
					char text[24];
					memset(text, 0, sizeof(text));
					strncpy(text, addr, 10);
					addr = strncat(text, GUI_TextEntryGetText(self.heap_memory_text), 10);
				}
				strcat(cmd, " -h ");
				strcat(cmd, addr);
			}
			break;
		}
	}

	if(GUI_WidgetGetState(self.vmu_disabled) == 0) {
		char number[12];
		sprintf(number, " -v %d", atoi(GUI_TextEntryGetText(self.vmu_number)));
		strcat(cmd, number);
	}

	if(GUI_WidgetGetState(self.screenshot)) {
		char hotkey[24];
		sprintf(hotkey, " -k 0x%lx", (uint32)SCREENSHOT_HOTKEY);
		strcat(cmd, hotkey);
	}

	if(GUI_WidgetGetState(self.alt_boot)) {
		char boot_file[24];
		sprintf(boot_file, " -b %s", ALT_BOOT_FILE);
		strcat(cmd, boot_file);
	}

	if(GUI_WidgetGetState(self.use_gpio)) {
		strcat(cmd, " --gpio");
	}

	for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.region_chk[i])) {
			char region[16];
			sprintf(region, " --region %d", i + 1);
			strcat(cmd, region);
			break;
		}
	}

	if(GUI_WidgetGetState(self.test_mode)) {
		strcat(cmd, " --test");
	}

	fprintf(fd, "%s\n", cmd);
	fprintf(fd, "console --show\n");
	fclose(fd);

	snprintf(subdir, sizeof(subdir), "%s/shortcuts/images", home);

	if(!DirExists(subdir)) {
		mkpath(subdir);
	}

	saveShortcutIcon(GUI_TextEntryGetText(self.linktext), subdir);
	isoLoader_ShowGames(self.settings);
}

static void setIcon(int size) {
	GUI_Surface *image, *surf;
	SDL_Surface *orig_s, *new_s, *temp_s;

	if(self.current_cover == self.default_cover) {
		surf = self.stdico;
	} else {
		surf = self.current_cover;
	}

	orig_s = GUI_SurfaceGet(surf);
	double scaling = (double)size / (double)orig_s->w;
	new_s = zoomSurface(orig_s, scaling, scaling, 1);

	if(!new_s) {
		return;
	}

	if(GUI_WidgetGetState(self.rotate180)) {
		temp_s = rotateSurface90Degrees(new_s, 2);
		if(temp_s) {
			SDL_FreeSurface(new_s);
			new_s = temp_s;
		}
	}

	image = GUI_SurfaceFrom("shortcut-icon-surface", new_s);

	if (image) {
		GUI_PictureSetImage(self.wlnkico, image);
		GUI_ObjectDecRef((GUI_Object *) image);
		self.slnkico = image;
	}
	GUI_WidgetMarkChanged(self.pages);
	GUI_WidgetMarkChanged(self.run_pane);
	updateIconFormatState();
}

void isoLoader_toggleIconSize(GUI_Widget *widget) {
	int i;

	for(i = 0; i < 5; ++i) {
		GUI_WidgetSetState(self.icosizebtn[i], 0);
	}

	GUI_WidgetSetState(widget, 1);
	setIcon(getIconSizeFromWidget(widget));
	updateIconFormatState();
}

void isoLoader_toggleIconFormat(GUI_Widget *widget) {
	int i;

	if(widget == self.icoformatbtn[1] && !canUsePvrFormat()) {
		return;
	}

	for(i = 0; i < 2; ++i) {
		GUI_WidgetSetState(self.icoformatbtn[i], 0);
	}

	GUI_WidgetSetState(widget, 1);
}

void isoLoader_toggleLinkName(GUI_Widget *widget) {
	char curtext[33];
	snprintf(curtext, 33, "%s", GUI_TextEntryGetText(widget));
	int state = !(curtext[0] != '_');

	if(strlen(curtext) < 3) {
		ipbin_meta_t *ipbin = (ipbin_meta_t *)self.boot_sector;
		ipbin->title[sizeof(ipbin->title)-1] = '\0';
		GUI_TextEntrySetText(self.linktext, trim_spaces2(ipbin->title));
	}

	GUI_WidgetSetState(self.btn_hidetext, state);
	check_link_file();	
}

void isoLoader_toggleHideName(GUI_Widget *widget) {
	int state = GUI_WidgetGetState(widget);
	char *curtext = (char *)GUI_TextEntryGetText(self.linktext);
	char text[NAME_MAX];

	if(state && curtext[0] != '_') {
		snprintf(text, NAME_MAX, "_%s", curtext);
		GUI_TextEntrySetText(self.linktext, text);
	}
	else if(!state && curtext[0] == '_') {
		snprintf(text, NAME_MAX, "%s", &curtext[1]);
		GUI_TextEntrySetText(self.linktext, text);
	}

	check_link_file();
}

void isoLoader_toggleOptions(GUI_Widget *widget) 
{
	for(int i = 0; i < sizeof(self.options_switch) >> 2; i++) {
		if(widget != self.options_switch[i]) {
			GUI_WidgetSetState(self.options_switch[i], 0);
		} else if(GUI_WidgetGetState(widget)) {
			GUI_CardStackShowIndex(self.options_panel, i);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
	GUI_WidgetMarkChanged(self.run_pane);
}

void isoLoader_togglePatchAddr(GUI_Widget *widget) {
	const char *name = GUI_ObjectGetName((GUI_Object *)widget);
	const char *text = GUI_TextEntryGetText(widget);
	uint32_t temp = strtoul(text, NULL, 16);

	if( (strlen(text) != 8) || (name[1] == 'a' && (!(temp & 0xffffff) 
							|| ((temp >> 24 != 0x0c) 
							&&  (temp >> 24 != 0x8c) 
							&&  (temp >> 24 != 0xac)))) 
							|| (name[1] == 'v' && !temp)) {
		GUI_TextEntrySetText(widget, (name[1] == 'a') ? "0c000000" : "00000000");
	}
	else {
		switch(name[1]) {
			case 'a':
				self.pa[name[2]-'1'] = strtoul(text, NULL, 16);
				break;
			case 'v':
				self.pv[name[2]-'1'] = strtoul(text, NULL, 16);
				break;
		}
	}
}

/* Switch to the selected volume */
void isoLoader_SwitchVolume(void *dir) {
	GUI_FileManagerSetPath(self.filebrowser, (char *)dir);
	highliteDevice();
}

void isoLoader_toggleOS(GUI_Widget *widget) {
	for(int i = 0; i < sizeof(self.os_chk) >> 2; i++) {
		if(widget != self.os_chk[i]) {
			GUI_WidgetSetState(self.os_chk[i], 0);
		}
	}
}

void isoLoader_toggleAsync(GUI_Widget *widget) {
	for(int i = 0; i < sizeof(self.async) >> 2; i++) {
		if(widget != self.async[i]) {
			GUI_WidgetSetState(self.async[i], 0);
		}
		else {
			GUI_WidgetSetState(self.async[i], 1);
		}
	}
}

void isoLoader_toggleDMA(GUI_Widget *widget) {
	
	if (GUI_WidgetGetState(widget) && self.isoldr != NULL && isoldr_can_use_dma(self.isoldr) > 1) {
		if (!strncmp(GUI_LabelGetText(self.async_label), "none", 4)) {
			GUI_LabelSetText(self.async_label, "true");
		}

		if (!GUI_WidgetGetState(self.async[0])) {
			isoLoader_toggleAsync(self.async[0]);
		}
		else {
			GUI_WidgetMarkChanged(self.async[0]);
		}
	}
	else {
		if (!strncmp(GUI_LabelGetText(self.async_label), "true", 4)) {
			GUI_LabelSetText(self.async_label, "none");
		}

		if (GUI_WidgetGetState(self.async[0])) {
			isoLoader_toggleAsync(self.async[8]);
		}
		else {
			GUI_WidgetMarkChanged(self.async[0]);
		}
	}
}

void isoLoader_toggleIRQ(GUI_Widget *widget) {
	if (GUI_WidgetGetState(widget) && GUI_WidgetGetState(self.memory_chk[3])) {
		GUI_WidgetSetState(self.memory_chk[1], 1);
		isoLoader_toggleMemory(self.memory_chk[1]);
	}
}

void isoLoader_toggleCDDA(GUI_Widget *widget) {

	if(!GUI_WidgetGetState(widget)) {
		isoLoader_toggleCDDA_Source(NULL);
		isoLoader_toggleCDDA_Dest(NULL);
		isoLoader_toggleCDDA_Pos(NULL);
		isoLoader_toggleCDDA_Chan(NULL);
		return;
	}

	isoLoader_toggleCDDA_Source(self.cdda_mode_src[1]);
	isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[1]);
	isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[1]);
	isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);

	if (GUI_WidgetGetState(self.memory_chk[3])) {
		GUI_WidgetSetState(self.memory_chk[1], 1);
		isoLoader_toggleMemory(self.memory_chk[1]);
	}
}

void isoLoader_toggleCDDA_Source(GUI_Widget *widget) {

	int dev = getDeviceType(GUI_FileManagerGetPath(self.filebrowser));

	if(dev == APP_DEVICE_SD) {
		GUI_WidgetSetState(self.cdda_mode_src[0], 1);
		GUI_WidgetSetState(self.cdda_mode_src[1], 0);
		return;
	}

	for(int i = 0; i < sizeof(self.cdda_mode_src) >> 2; i++) {
		if(widget != self.cdda_mode_src[i]) {
			GUI_WidgetSetState(self.cdda_mode_src[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
}

void isoLoader_toggleCDDA_Dest(GUI_Widget *widget) {

	for(int i = 0; i < sizeof(self.cdda_mode_dst) >> 2; i++) {
		if(widget != self.cdda_mode_dst[i]) {
			GUI_WidgetSetState(self.cdda_mode_dst[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
}

void isoLoader_toggleCDDA_Pos(GUI_Widget *widget) {

	for(int i = 0; i < sizeof(self.cdda_mode_pos) >> 2; i++) {
		if(widget != self.cdda_mode_pos[i]) {
			GUI_WidgetSetState(self.cdda_mode_pos[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
}

void isoLoader_toggleCDDA_Chan(GUI_Widget *widget) {

	for(int i = 0; i < sizeof(self.cdda_mode_ch) >> 2; i++) {
		if(widget != self.cdda_mode_ch[i]) {
			GUI_WidgetSetState(self.cdda_mode_ch[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
}

static int getActiveWidgetIndex(GUI_Widget **widgets, size_t count) {
	for(int i = 0; i < count; i++) {
		if(GUI_WidgetGetState(widgets[i])) {
			return i;
		}
	}
	return -1;
}

uint32 getModeCDDA() {
	uint32 mode = CDDA_MODE_EXTENDED;
	int index;

	index = getActiveWidgetIndex(self.cdda_mode_src, sizeof(self.cdda_mode_src) >> 2);
	if (index == 0) {
		mode |= CDDA_MODE_SRC_PIO;
	} else {
		mode |= CDDA_MODE_SRC_DMA;
	}

	index = getActiveWidgetIndex(self.cdda_mode_dst, sizeof(self.cdda_mode_dst) >> 2);
	if (index == 0) {
		mode |= CDDA_MODE_DST_PIO;
	} else if(index == 1) {
		mode |= CDDA_MODE_DST_DMA;
	} else {
		mode |= CDDA_MODE_DST_SQ;
	}

	index = getActiveWidgetIndex(self.cdda_mode_pos, sizeof(self.cdda_mode_pos) >> 2);
	if (index == 0) {
		mode |= CDDA_MODE_POS_TMU1;
	} else {
		mode |= CDDA_MODE_POS_TMU2;
	}

	index = getActiveWidgetIndex(self.cdda_mode_ch, sizeof(self.cdda_mode_ch) >> 2);
	if (index == 0) {
		mode |= CDDA_MODE_CH_FIXED;
	} else {
		mode |= CDDA_MODE_CH_ADAPT;
	}
	if(self.cdda_shift && GUI_WidgetGetState(self.cdda_shift)) {
		mode |= CDDA_MODE_BUF_SHIFT;
	}
	return mode;
}

void setModeCDDA(uint32 mode) {

	if(!mode) {
		GUI_WidgetSetState(self.cdda, 0);
		isoLoader_toggleCDDA(self.cdda);
		if(self.cdda_shift) {
			GUI_WidgetSetState(self.cdda_shift, 0);
		}
		return;
	}

	if (!GUI_WidgetGetState(self.cdda)) {
		GUI_WidgetSetState(self.cdda, 1);
		isoLoader_toggleCDDA(self.cdda);
	}

	/* Backward compatibility for v0.8 beta and some 0.6.x */
	if (mode < CDDA_MODE_EXTENDED) {
		switch (mode) {
			case CDDA_MODE_DMA_TMU2:
				isoLoader_toggleCDDA_Source(self.cdda_mode_src[1]);
				isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[1]);
				isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[1]);
				isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);
				break;
			case CDDA_MODE_DMA_TMU1:
				isoLoader_toggleCDDA_Source(self.cdda_mode_src[1]);
				isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[1]);
				isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[0]);
				isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);
				break;
			case CDDA_MODE_SQ_TMU2:
				isoLoader_toggleCDDA_Source(self.cdda_mode_src[0]);
				isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[2]);
				isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[1]);
				isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);
				break;
			case CDDA_MODE_SQ_TMU1:
				isoLoader_toggleCDDA_Source(self.cdda_mode_src[0]);
				isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[2]);
				isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[0]);
				isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);
				break;
			default:
				break;
		}
		if(self.cdda_shift) {
			GUI_WidgetSetState(self.cdda_shift, 0);
		}
		return;
	}

	if (mode & CDDA_MODE_SRC_PIO) {
		isoLoader_toggleCDDA_Source(self.cdda_mode_src[0]);
	} else {
		isoLoader_toggleCDDA_Source(self.cdda_mode_src[1]);
	}

	if (mode & CDDA_MODE_DST_PIO) {
		isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[0]);
	} else if (mode & CDDA_MODE_DST_DMA) {
		isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[1]);
	} else {
		isoLoader_toggleCDDA_Dest(self.cdda_mode_dst[2]);
	}

	if (mode & CDDA_MODE_POS_TMU1) {
		isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[0]);
	} else {
		isoLoader_toggleCDDA_Pos(self.cdda_mode_pos[1]);
	}

	if (mode & CDDA_MODE_CH_FIXED) {
		isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[0]);
	} else {
		isoLoader_toggleCDDA_Chan(self.cdda_mode_ch[1]);
	}

	if(self.cdda_shift) {
		GUI_WidgetSetState(self.cdda_shift, (mode & CDDA_MODE_BUF_SHIFT) ? 1 : 0);
	}
}

void isoLoader_toggleHeap(GUI_Widget *widget) 
{
	for(int i = 0; i < sizeof(self.heap) >> 2; i++) {
		if (!self.heap[i]) {
			break;
		} if(widget != self.heap[i]) {
			GUI_WidgetSetState(self.heap[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
}

void isoLoader_toggleMemory(GUI_Widget *widget) {
	
	int i;
	
	for(i = 0; self.memory_chk[i]; i++) {
		if(widget != self.memory_chk[i]) {
			GUI_WidgetSetState(self.memory_chk[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}
	
	if(!strncmp(GUI_ObjectGetName((GUI_Object *) widget), "memory-text", 12)) {
		GUI_WidgetSetState(self.memory_chk[i-1], 1);
	}
	
	if(GUI_WidgetGetState(self.memory_chk[3]) && 
		GUI_WidgetGetState(self.boot_mode_chk[BOOT_MODE_IPBIN])) {
		
		GUI_WidgetSetState(self.boot_mode_chk[BOOT_MODE_IPBIN], 0);
		GUI_WidgetSetState(self.boot_mode_chk[BOOT_MODE_IPBIN_TRUNC], 1);
		
	} else if(GUI_WidgetGetState(self.memory_chk[4]) && 
		(GUI_WidgetGetState(self.boot_mode_chk[BOOT_MODE_IPBIN]) || 
		GUI_WidgetGetState(self.boot_mode_chk[BOOT_MODE_IPBIN_TRUNC]))) {
		
		GUI_WidgetSetState(self.boot_mode_chk[BOOT_MODE_IPBIN], 0);
		GUI_WidgetSetState(self.boot_mode_chk[BOOT_MODE_IPBIN_TRUNC], 0);
		GUI_WidgetSetState(self.boot_mode_chk[BOOT_MODE_DIRECT], 1);
	}
}

void isoLoader_toggleBootMode(GUI_Widget *widget) {
	
	for(int i = 0; i < sizeof(self.boot_mode_chk) >> 2; i++) {
		if(widget != self.boot_mode_chk[i]) {
			GUI_WidgetSetState(self.boot_mode_chk[i], 0);
		}
	}
}

void isoLoader_toggleExtension(GUI_Widget *widget) {
	if (GUI_WidgetGetState(widget)) {
		GUI_WidgetSetState(self.irq, 1);
		if (GUI_WidgetGetState(self.memory_chk[3])) {
			GUI_WidgetSetState(self.memory_chk[0], 1);
			isoLoader_toggleMemory(self.memory_chk[0]);
		}
	}
}

void isoLoader_toggleRegion(GUI_Widget *widget) {
	for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
		if(widget != self.region_chk[i]) {
			GUI_WidgetSetState(self.region_chk[i], 0);
		} else {
			GUI_WidgetSetState(widget, 1);
		}
	}

	if (self.image_type == IMAGE_TYPE_ROM_NAOMI) {
		char path[NAME_MAX];
		snprintf(path, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);
		showROMInfo(path);
	}
}

void isoLoader_toggleVMU(GUI_Widget *widget) {
	GUI_WidgetSetState(widget, 1);

	if (widget != self.vmu_disabled) {
		GUI_WidgetSetState(self.vmu_disabled, 0);
		GUI_WidgetSetState(self.irq, 1);
		isoLoader_toggleIRQ(self.irq);
	}
	if (widget != self.vmu_shared) {
		GUI_WidgetSetState(self.vmu_shared, 0);
	}
	if (widget != self.vmu_priv) {
		GUI_WidgetSetState(self.vmu_priv, 0);
	}
	if (widget != self.vmu_priv_1mb) {
		GUI_WidgetSetState(self.vmu_priv_1mb, 0);
	}
}

void isoLoader_FwItemClick(dirent_fm_t *fm_ent) {
	if (!fm_ent) {
		return;
	}
	dirent_t *ent = &fm_ent->ent;

	if (ent->attr != O_DIR) {
		char noext[128];
		size_t len = strlen(ent->name) - 4;
		memset(noext, 0, sizeof(noext));
		strncpy(noext, ent->name, len);
		GUI_TextEntrySetText(self.device, noext);

		if(GUI_FileManagerGetSelectedItem(self.fw_browser) != fm_ent->index) {
			GUI_FileManagerSetSelectedItem(self.fw_browser, fm_ent->index);
		}
	}
	else if(ent->name[0] == '.' && ent->name[1] == '.') {
		GUI_TextEntrySetText(self.device, "auto");
	}
}

void isoLoader_FwItemSelect(dirent_fm_t *fm_ent) {
	isoLoader_FwItemClick(fm_ent);
}

void isoLoader_Run(GUI_Widget *widget) {

	char filepath[NAME_MAX];
	const char *tmpval;
	uint32 addr = ISOLDR_DEFAULT_ADDR_LOW;
	(void)widget;

	memset(filepath, 0, NAME_MAX);
	snprintf(filepath, NAME_MAX, "%s/%s", 
				GUI_FileManagerGetPath(self.filebrowser), 
				self.filename);

	StopCDDATrack();
	stopFFplayPlayback();
	if(!GUI_WidgetGetState(self.fastboot)) {
		ScreenFadeOutEx("Starting...", 1);
	}
	if(GUI_CardStackGetIndex(self.pages) != 0) {
		isoLoader_SavePreset(NULL);
	}
	int want_test_mode = GUI_WidgetGetState(self.test_mode);

	if(self.isoldr) {
		free(self.isoldr);
		self.isoldr = NULL;
	}
	self.isoldr = isoldr_get_info(filepath, want_test_mode);

	if(self.isoldr == NULL) {
		ShowConsole();
		ScreenFadeIn();
		return;
	}

	char *preset = isoldr_find_preset(filepath, self.md5, 0);
	if(isoldr_apply_preset(self.isoldr, preset) == (uintptr_t)-1) {
		ShowConsole();
		ScreenFadeIn();
		return;
	}

	for(int i = 0; i < sizeof(self.async) >> 2; ++i) {
		if (GUI_WidgetGetState(self.async[i])) {
			if (i) {
				self.isoldr->emu_async = atoi(GUI_LabelGetText(GUI_ButtonGetCaption(self.async[i])));
			} else {
				self.isoldr->emu_async = 0;
			}
			break;
		}
	}

	self.isoldr->use_irq = GUI_WidgetGetState(self.irq);
	self.isoldr->syscalls = GUI_WidgetGetState(self.low);
	if(GUI_WidgetGetState(self.cdda)) {
		self.isoldr->emu_cdda = getModeCDDA();
	}
	else {
		self.isoldr->emu_cdda = CDDA_MODE_DISABLED;
	}

	for(int i = 0; i < sizeof(self.heap) >> 2; i++) {
		if(GUI_WidgetGetState(self.heap[i])) {
			if (i <= HEAP_MODE_MAPLE) {
				self.isoldr->heap = i;
			} else {
				tmpval = GUI_ObjectGetName((GUI_Object *)self.heap[i]);

				if(strlen(tmpval) < 8) {
					char text[24];
					memset(text, 0, sizeof(text));
					strncpy(text, tmpval, 10);
					tmpval = strncat(text, GUI_TextEntryGetText(self.heap_memory_text), 10);
				}

				self.isoldr->heap = strtoul(tmpval, NULL, 16);
			}
			break;
		}
	}

	self.isoldr->use_dma = GUI_WidgetGetState(self.dma);
	self.isoldr->alt_read = GUI_WidgetGetState(self.alt_read);
	self.isoldr->fast_boot = GUI_WidgetGetState(self.fastboot);

	tmpval = GUI_TextEntryGetText(self.device);

	if(strncmp(tmpval, "auto", 4) != 0) {
		strncpy(self.isoldr->fs_dev, tmpval, sizeof(self.isoldr->fs_dev));
	}

	if(self.current_cover && self.current_cover != self.default_cover && !self.isoldr->fast_boot) {

		SDL_Surface *surf = GUI_SurfaceGet(self.current_cover);

		if(surf) {
			self.isoldr->gdtex = (uint32)surf->pixels;
		}
	}

	for(int i = 0; i < sizeof(self.os_chk) >> 2; i++) {
		if(i && GUI_WidgetGetState(self.os_chk[i])) {
			self.isoldr->exec.type = i;
			break;
		}
	}

	for(int i = 0; i < sizeof(self.boot_mode_chk) >> 2; i++) {
		if(i && GUI_WidgetGetState(self.boot_mode_chk[i])) {
			self.isoldr->boot_mode = i;
			break;
		}
	}

	for(int i = 0; self.memory_chk[i]; i++) {

		if(GUI_WidgetGetState(self.memory_chk[i])) {

			tmpval = GUI_ObjectGetName((GUI_Object *)self.memory_chk[i]);

			if(strlen(tmpval) < 8) {
				char text[24];
				memset(text, 0, sizeof(text));
				strncpy(text, tmpval, 10);
				tmpval = strncat(text, GUI_TextEntryGetText(self.memory_text), 10);
			}
			addr = strtoul(tmpval, NULL, 16);
			break;
		}
	}

	for(int i = 0; i < sizeof(self.isoldr->patch_addr) >> 2; ++i) {
		if(self.pa[i] & 0xffffff) {
			self.isoldr->patch_addr[i] = self.pa[i];
			self.isoldr->patch_value[i] = self.pv[i];
		}
	}

	if(GUI_WidgetGetState(self.vmu_disabled) == 0) {

		self.isoldr->emu_vmu = atoi(GUI_TextEntryGetText(self.vmu_number));

		char fn[32];
		snprintf(fn, sizeof(fn), "vmu%03ld.vmd", self.isoldr->emu_vmu);
		char *priv_path = relativeFilename(fn);
		int priv_size = FileSize(priv_path);

		if(GUI_WidgetGetState(self.vmu_shared)) {

			if (priv_size > 0) {
				fs_unlink(priv_path);
			}

		} else {
			char vmupath[NAME_MAX];
			memset(vmupath, 0, NAME_MAX);

			if(GUI_WidgetGetState(self.vmu_priv_1mb)) {
				snprintf(vmupath, sizeof(vmupath),
					"%s/apps/%s/resources/empty_vmu_1024kb.vmd",
					getenv("PATH"), lib_get_name() + 4);
			} else {
				snprintf(vmupath, sizeof(vmupath),
					"%s/apps/%s/resources/empty_vmu_128kb.vmd",
					getenv("PATH"), lib_get_name() + 4);
			}
			int src_size = FileSize(vmupath);

			if (src_size > 0 && priv_size != src_size) {
				if (priv_size > 0) {
					fs_unlink(priv_path);
				}
				CopyFile(vmupath, priv_path, 0);
			}
		}
	}
	else {
		self.isoldr->emu_vmu = 0;
	}

	self.isoldr->scr_hotkey = GUI_WidgetGetState(self.screenshot) ? SCREENSHOT_HOTKEY : 0;

	if(self.image_type != IMAGE_TYPE_ROM_NAOMI) {
		if(GUI_WidgetGetState(self.alt_boot)) {
			isoldr_set_boot_file(self.isoldr, filepath, ALT_BOOT_FILE);
		}
	}

	self.isoldr->use_gpio = GUI_WidgetGetState(self.use_gpio);

	for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.region_chk[i])) {
			self.isoldr->region = i + 1;
			break;
		}
	}

	isoldr_exec(self.isoldr, addr);

	/* If we there, then something wrong... */
	ShowConsole();
	ScreenFadeIn();
	free(self.isoldr);
	self.isoldr = NULL;
}

static void unloadFFmpegModules(void) {
	if(!self.ffmpeg_modules_loaded) {
		return;
	}
	stopFFplayPlayback();
	for(int i = 0; i < FFMPEG_MODULES_COUNT; i++) {
		if(self.ffmpeg_modules[i]) {
			CloseModule(self.ffmpeg_modules[i]);
			self.ffmpeg_modules[i] = NULL;
		}
	}
	self.ffmpeg_modules_loaded = false;
	clearFFplayExports();
}

static void loadFFmpegModules(void) {
	if(!self.ffmpeg_modules_loaded) {
		for(int i = 0; i < FFMPEG_MODULES_COUNT; i++) {
			char fn[NAME_MAX];
			snprintf(fn, NAME_MAX, "%s/modules/%s.klf", getenv("PATH"), ffmpeg_module_names[i]);
			self.ffmpeg_modules[i] = OpenModule(fn);
		}
		self.ffmpeg_modules_loaded = true;
		self.ffplay = (int (*)(const char *, ffplay_params_t *))GET_EXPORT_ADDR("ffplay");
		self.ffplay_shutdown = (void (*)(void))GET_EXPORT_ADDR("ffplay_shutdown");
		self.ffplay_toggle_pause = (void (*)(void))GET_EXPORT_ADDR("ffplay_toggle_pause");
		self.ffplay_is_playing = (int (*)(void))GET_EXPORT_ADDR("ffplay_is_playing");
		self.ffplay_is_paused = (int (*)(void))GET_EXPORT_ADDR("ffplay_is_paused");
		self.ffplay_set_volume = (void (*)(int))GET_EXPORT_ADDR("ffplay_set_volume");
	}
}

static void *selectFile_worker(void *p) {
	(void)p;
	char filename[NAME_MAX];
	uint32_t last_id = 0;
	int trailer_playing = 0;
	char *trailer_path = NULL;
	int trailer_exists = 0;

	mutex_lock(&self.select_mutex);

	while(self.thd_running) {

		while(!self.select_new && self.thd_running) {
			cond_wait(&self.select_cond, &self.select_mutex);
		}

		if(!self.thd_running) {
			break;
		}

		strcpy(filename, self.select_filename);
		self.select_new = 0;
		last_id = self.select_id;

		mutex_unlock(&self.select_mutex);

		if(IsCDDATrackPlaying() || ffplayIsActive()) {
			int vol = GetVolumeFromSettings();
			if(vol < 0) vol = 240;

			for(int i = AUDIO_FADE_STEPS - 1; i >= 0; i--) {
				int new_vol = vol * i / AUDIO_FADE_STEPS;
				if(IsCDDATrackPlaying()) SetCDDAVolume(new_vol);
				if(ffplayIsActive()) self.ffplay_set_volume(new_vol);
				thd_sleep(AUDIO_FADE_STEP_MS);
			}
		}
		StopCDDATrack();
		stopFFplayPlayback();

		setTitle("Loading...");
		GUI_PanelSetBackground(self.cover_widget, self.default_cover);
		self.current_cover = self.default_cover;
		self.cover_src_path[0] = '\0';

		strncpy(self.filename, filename, NAME_MAX);
		trailer_path = relativeFilename("trailer.avi");
		trailer_exists = FileExists(trailer_path);

		showCover();
		isoLoader_LoadPreset(NULL);

		mutex_lock(&self.select_mutex);
		if(last_id != self.select_id) {
			mutex_unlock(&self.select_mutex);
			goto next_item;
		}
		mutex_unlock(&self.select_mutex);

		trailer_playing = 0;

		if(trailer_exists) {
			loadFFmpegModules();

			if(self.ffplay) {
				if(self.current_cover != self.default_cover) {
					int cover_elapsed = 0;

					while(cover_elapsed < COVER_DISPLAY_MS) {
						thd_sleep(COVER_DISPLAY_STEP_MS);
						cover_elapsed += COVER_DISPLAY_STEP_MS;
						mutex_lock(&self.select_mutex);

						if(last_id != self.select_id) {
							mutex_unlock(&self.select_mutex);
							goto next_item;
						}
						mutex_unlock(&self.select_mutex);
					}
				}
				if(GUI_CardStackGetIndex(self.pages) == 0) {
					ffplay_params_t params;
					ffplay_params_init(&params);
					params.loop = 1;
					params.fade_in = 1000;

					getWidgetAbsolutePosition(self.cover_widget,
						&params.x, &params.y,
						&params.width, &params.height);

					if(self.ffplay(trailer_path, &params) == 0) {
						trailer_playing = 1;
						thd_sleep(50);
					}
				}
			}
		}

		if(GUI_WidgetGetState(self.cdda) && !trailer_playing) {
			char filepath[NAME_MAX];
			size_t track_size = GetCDDATrackFilename(5,
				GUI_FileManagerGetPath(self.filebrowser), filename, filepath);

			if(track_size) {
				do {
					track_size = GetCDDATrackFilename((random() % 15) + 4,
									GUI_FileManagerGetPath(self.filebrowser), filename, filepath);
				} while(track_size < (5 << 10));
				PlayCDDATrack(filepath, 0);
			}
		}

	next_item:
		mutex_lock(&self.select_mutex);
	}

	mutex_unlock(&self.select_mutex);
	return NULL;
}

static void selectFile(char *name, int index) {

	GUI_WidgetSetEnabled(self.btn_run, 1);

	if(GUI_FileManagerGetSelectedItem(self.filebrowser) != index) {
		GUI_FileManagerSetSelectedItem(self.filebrowser, index);
	}

	self.current_item = index;
	// strncpy(self.filename, name, NAME_MAX);
	highliteDevice();

	mutex_lock(&self.select_mutex);
	strncpy(self.select_filename, name, NAME_MAX);
	self.select_new = 1;
	self.select_id++;
	cond_signal(&self.select_cond);
	mutex_unlock(&self.select_mutex);

	if (GUI_WidgetGetFlags(self.settings) & WIDGET_DISABLED) {
		GUI_WidgetSetEnabled(self.settings, 1);
		GUI_WidgetSetEnabled(self.link, 1);
		GUI_WidgetSetEnabled(self.extensions, 1);
	}
}


static void changeDir(dirent_t *ent) {
	self.current_item = -1;
	self.current_item_dir = -1;
	memset(self.filename, 0, NAME_MAX);
	GUI_FileManagerChangeDir(self.filebrowser, ent->name, ent->size);
	highliteDevice();
	GUI_WidgetSetEnabled(self.btn_run, 0);
}

enum {
	IMG_PRIORITY_NONE = 0,
	IMG_PRIORITY_OTHER,
	IMG_PRIORITY_DNI,
	IMG_PRIORITY_GDI
};

static int getImagePriority(const char *filename) {
	int len = strlen(filename);
	if(len < 5) {
		return IMG_PRIORITY_NONE;
	}
	const char *ext = filename + len - 4;

	if(strncasecmp(ext, ".gdi", 4) == 0) return IMG_PRIORITY_GDI;
	if(strncasecmp(ext, ".dni", 4) == 0) return IMG_PRIORITY_DNI;
	if(strncasecmp(ext, ".iso", 4) == 0) return IMG_PRIORITY_OTHER;
	if(strncasecmp(ext, ".cdi", 4) == 0) return IMG_PRIORITY_OTHER;
	if(strncasecmp(ext, ".cso", 4) == 0) return IMG_PRIORITY_OTHER;

	return IMG_PRIORITY_NONE;
}

static int scanDirectoryForImage(const char *dir_path, const char *dir_name, char *result) {
	file_t fd = fs_open(dir_path, O_RDONLY | O_DIR);
	if(fd == FILEHND_INVALID) {
		return 0;
	}

	int file_count = 0;
	int subdir_found = 0;
	int best_priority = IMG_PRIORITY_NONE;
	int same_priority_count = 0;
	const dirent_t *dent;

	result[0] = '\0';

	while((dent = fs_readdir(fd)) != NULL) {
		if(++file_count > 100) {
			break;
		}
		if(dent->name[0] == '.') {
			continue;
		}
		if(dent->attr == O_DIR) {
			subdir_found = 1;
			break;
		}

		int priority = getImagePriority(dent->name);
		if(priority == IMG_PRIORITY_NONE) {
			continue;
		}

		if(priority > best_priority) {
			best_priority = priority;
			same_priority_count = 1;
			snprintf(result, NAME_MAX, "%s/%s", dir_name, dent->name);
		}
		else if(priority == best_priority) {
			same_priority_count++;
		}
	}
	fs_close(fd);

	if(subdir_found || same_priority_count != 1) {
		result[0] = '\0';
		return 0;
	}

	return (result[0] != '\0');
}

void isoLoader_ItemChange(dirent_fm_t *fm_ent, int change_dir) {
	if(!fm_ent) {
		return;
	}

	dirent_t *ent = &fm_ent->ent;

	if(ent->attr == O_DIR && self.current_item_dir != fm_ent->index) {
		char filepath[NAME_MAX];
		char found_image[NAME_MAX];

		snprintf(filepath, NAME_MAX, "%s/%s",
			GUI_FileManagerGetPath(self.filebrowser), ent->name);

		if(scanDirectoryForImage(filepath, ent->name, found_image)) {
			selectFile(found_image, fm_ent->index);
			self.current_item_dir = fm_ent->index;
			return;
		}

		if(change_dir) {
			changeDir(ent);
		}
	}
	else if(self.current_item == fm_ent->index) {
		isoLoader_Run(NULL);
	}
	else if(IsFileSupportedByApp(self.app, ent->name)) {
		selectFile(ent->name, fm_ent->index);
		self.current_item_dir = -1;
	}
}

void isoLoader_ItemClick(dirent_fm_t *fm_ent) {
	isoLoader_ItemChange(fm_ent, 1);
}

void isoLoader_ItemContextClick(dirent_fm_t *fm_ent) {

	if (self.current_item != fm_ent->index) {

		dirent_t *ent = &fm_ent->ent;

		if(ent->attr == O_DIR) {
			changeDir(ent);
		} else {
			isoLoader_ItemChange(fm_ent, 1);
		}
	} else {
		isoLoader_ShowSettings(self.settings);
	}
}

void isoLoader_ItemSelect(dirent_fm_t *fm_ent) {
	isoLoader_ItemChange(fm_ent, 0);
}


void isoLoader_DefaultPreset() {
	isoldr_info_t dummy = {0};
	isoldr_info_t *info = self.isoldr;

	if(!info) {
		dummy.image_type = self.image_type;
		info = &dummy;
	}

	uintptr_t exec_addr = isoldr_apply_preset(info, NULL);

	if(GUI_WidgetGetState(self.dma) != (int)info->use_dma) {
		GUI_WidgetSetState(self.dma, info->use_dma);
		isoLoader_toggleDMA(self.dma);
		if(!info->use_dma) {
			isoLoader_toggleAsync(self.async[8]);
		}
	}

	GUI_TextEntrySetText(self.device,
		(info->fs_dev[0] && strncmp(info->fs_dev, "auto", 4)) ? info->fs_dev : "auto");
	GUI_WidgetSetState(self.preset, 0);
	setModeCDDA(info->emu_cdda);
	GUI_WidgetSetState(self.alt_read, info->alt_read);
	GUI_WidgetSetState(self.irq, info->use_irq);
	GUI_WidgetSetState(self.low, info->syscalls);
	isoLoader_toggleVMU(info->emu_vmu ? self.vmu_shared : self.vmu_disabled);
	GUI_WidgetSetState(self.screenshot, info->scr_hotkey ? 1 : 0);
	GUI_WidgetSetState(self.use_gpio, info->use_gpio);
	GUI_WidgetSetState(self.test_mode, 0);

	int region = (int)info->region;
	if(region < 1 || region > (int)(sizeof(self.region_chk) >> 2)) {
		region = 1;
	}
	GUI_WidgetSetState(self.region_chk[region - 1], 1);
	isoLoader_toggleRegion(self.region_chk[region - 1]);

	GUI_WidgetSetState(self.os_chk[BIN_TYPE_AUTO], 1);
	isoLoader_toggleOS(self.os_chk[BIN_TYPE_AUTO]);

	char mem_str[12];
	snprintf(mem_str, sizeof(mem_str), "0x%08lx", (uint32)exec_addr);

	for(int mi = 0; self.memory_chk[mi]; mi++) {
		char *mname = (char *)GUI_ObjectGetName((GUI_Object *)self.memory_chk[mi]);
		int mlen = strlen(mname);

		if(!strncmp(mname, mem_str, sizeof(mem_str)) || mlen < 8) {
			GUI_WidgetSetState(self.memory_chk[mi], 1);
			isoLoader_toggleMemory(self.memory_chk[mi]);
			if(mlen < 8) {
				GUI_TextEntrySetText(self.memory_text, &mem_str[3]);
			}
			break;
		}
	}

	GUI_WidgetSetState(self.boot_mode_chk[info->boot_mode], 1);
	isoLoader_toggleBootMode(self.boot_mode_chk[info->boot_mode]);
}

void isoLoader_RemovePreset(GUI_Widget *widget) {
	(void)widget;

	if (!self.filename[0]) {
		return;
	}

	char filepath[NAME_MAX];
	snprintf(filepath, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);
	char *preset_filename = isoldr_make_preset_filename(filepath, self.md5);

	if (preset_filename != NULL) {
		if (fs_unlink(preset_filename) == 0) {
			ds_printf("DS_OK: Preset removed: %s\n", preset_filename);
			GUI_LabelSetText(self.preset_status, "Removed");
		}
		else {
			ds_printf("DS_INFO: No preset found: %s\n", preset_filename);
			GUI_LabelSetText(self.preset_status, "Not found");
		}
	}
}

int isoLoader_SavePreset(GUI_Widget *widget) {

	if(!self.filename[0] || (widget == NULL && !GUI_WidgetGetState(self.preset))) {
		return 0;
	}

	ipbin_meta_t *ipbin = (ipbin_meta_t *)self.boot_sector;
	char tmpbuf[24];
	char title[32];
	uintptr_t loader_addr = ISOLDR_DEFAULT_ADDR_LOW;
	isoldr_info_t info;
	int ffplay_paused = 0;

	if(self.ffplay && self.ffplay_is_playing() && !self.ffplay_is_paused()) {
		self.ffplay_toggle_pause();
		ffplay_paused = 1;
	}
	PauseCDDATrack();

	char filepath[NAME_MAX];
	snprintf(filepath, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);
	char *filename = isoldr_make_preset_filename(filepath, self.md5);

	memset(&info, 0, sizeof(info));
	info.image_type = self.image_type;
	memset(title, 0, sizeof(title));

	for(int i = 1; i < sizeof(self.async) >> 2; i++) {
		if(GUI_WidgetGetState(self.async[i])) {
			info.emu_async = atoi(GUI_LabelGetText(GUI_ButtonGetCaption(self.async[i])));
			break;
		}
	}

	for(int i = 0; i < sizeof(self.os_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.os_chk[i])) {
			info.exec.type = i;
			break;
		}
	}

	for(int i = 0; i < sizeof(self.boot_mode_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.boot_mode_chk[i])) {
			info.boot_mode = i;
			break;
		}
	}

	for(int i = 0; i < sizeof(self.heap) >> 2; i++) {
		if(self.heap[i] && GUI_WidgetGetState(self.heap[i])) {
			if (i <= HEAP_MODE_MAPLE) {
				info.heap = i;
			} else {
				char *tmpval = (char *)GUI_ObjectGetName((GUI_Object *)self.heap[i]);

				if(strlen(tmpval) < 8) {
					strncpy(tmpbuf, tmpval, 10);
					tmpval = strncat(tmpbuf, GUI_TextEntryGetText(self.heap_memory_text), 10);
				}
				info.heap = strtoul(tmpval, NULL, 16);
			}
			break;
		}
	}

	if(GUI_WidgetGetState(self.cdda)) {
		info.emu_cdda = getModeCDDA();
	}

	for(int i = 0; self.memory_chk[i]; i++) {
		if(GUI_WidgetGetState(self.memory_chk[i])) {
			char *tmpval = (char *)GUI_ObjectGetName((GUI_Object *)self.memory_chk[i]);
			strncpy(tmpbuf, tmpval, 10);

			if(strlen(tmpval) < 8) {
				strncat(tmpbuf, GUI_TextEntryGetText(self.memory_text), 10);
			}
			loader_addr = strtoul(tmpbuf, NULL, 16);
			break;
		}
	}

	for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
		if(GUI_WidgetGetState(self.region_chk[i])) {
			info.region = i + 1;
			break;
		}
	}

	if(self.image_type == IMAGE_TYPE_ROM_NAOMI) {
		strncpy(title, GUI_LabelGetText(self.title), sizeof(title) - 1);
		title[sizeof(title) - 1] = '\0';
	}
	else {
		trim_spaces(ipbin->title, title, sizeof(ipbin->title));
	}

	if(GUI_WidgetGetState(self.vmu_disabled) == 0) {
		info.emu_vmu = atoi(GUI_TextEntryGetText(self.vmu_number));
	}

	info.use_dma = GUI_WidgetGetState(self.dma);
	info.use_irq = GUI_WidgetGetState(self.irq);
	info.syscalls = GUI_WidgetGetState(self.low);
	info.fast_boot = GUI_WidgetGetState(self.fastboot);
	info.alt_read = GUI_WidgetGetState(self.alt_read);
	info.use_gpio = GUI_WidgetGetState(self.use_gpio);
	info.scr_hotkey = GUI_WidgetGetState(self.screenshot) ? SCREENSHOT_HOTKEY : 0;
	info.patch_addr[0] = self.pa[0];
	info.patch_value[0] = self.pv[0];
	info.patch_addr[1] = self.pa[1];
	info.patch_value[1] = self.pv[1];
	strncpy(info.fs_dev, GUI_TextEntryGetText(self.device), sizeof(info.fs_dev) - 1);

	const char *alt_file = GUI_WidgetGetState(self.alt_boot) ? ALT_BOOT_FILE : NULL;
	int result = isoldr_save_preset(&info, filename, title, loader_addr, alt_file);

	if(ffplay_paused) {
		self.ffplay_toggle_pause();
	}
	ResumeCDDATrack();

	if(widget && result == 0) {
		GUI_LabelSetText(self.preset_status, "Saved");
	}
	return result;
}

int isoLoader_LoadPreset(GUI_Widget *widget) {

	if (!self.filename[0]) {
		isoLoader_DefaultPreset();
		return -1;
	}

	char filepath[NAME_MAX];
	snprintf(filepath, NAME_MAX, "%s/%s", GUI_FileManagerGetPath(self.filebrowser), self.filename);
	char *filename = isoldr_find_preset(filepath, self.md5, !!widget);

	if(self.isoldr) {
		free(self.isoldr);
		self.isoldr = NULL;
	}

	self.isoldr = isoldr_get_info(filepath, 0);

	if (!self.isoldr) {
		self.isoldr = (isoldr_info_t *)malloc(sizeof(isoldr_info_t));
		if (!self.isoldr) {
			isoLoader_DefaultPreset();
			return -1;
		}
		memset(self.isoldr, 0, sizeof(isoldr_info_t));
		self.isoldr->image_type = self.image_type;
		strncpy(self.isoldr->image_file, filepath, sizeof(self.isoldr->image_file) - 1);
	}

	int detected_type = self.isoldr->exec.type;
	uintptr_t exec_addr = isoldr_apply_preset(self.isoldr, filename);

	if (exec_addr == (uintptr_t)-1) {
		ds_printf("DS_ERROR: Can't parse preset\n");
		free(self.isoldr);
		self.isoldr = NULL;
		isoLoader_DefaultPreset();
		return -1;
	}

	if(filename == NULL) {
		GUI_WidgetSetState(self.preset, 0);
	}

	int bin_type = (self.isoldr->exec.type != BIN_TYPE_AUTO) ? self.isoldr->exec.type : detected_type;

	GUI_WidgetSetState(self.dma, self.isoldr->use_dma);
	isoLoader_toggleDMA(self.dma);
	GUI_WidgetSetState(self.alt_read, self.isoldr->alt_read);

	if (self.isoldr->emu_async == 0) {
		GUI_WidgetSetState(self.async[0], 1);
		isoLoader_toggleAsync(self.async[0]);
	} else {
		for(int i = 1; i < sizeof(self.async) >> 2; i++) {
			int val = atoi(GUI_LabelGetText(GUI_ButtonGetCaption(self.async[i])));
			if(self.isoldr->emu_async == val) {
				GUI_WidgetSetState(self.async[i], 1);
				isoLoader_toggleAsync(self.async[i]);
				break;
			}
		}
	}

	setModeCDDA(self.isoldr->emu_cdda);
	GUI_WidgetSetState(self.fastboot, self.isoldr->fast_boot);
	GUI_WidgetSetState(self.screenshot, self.isoldr->scr_hotkey ? 1 : 0);
	GUI_WidgetSetState(self.low, self.isoldr->syscalls);
	GUI_WidgetSetState(self.use_gpio, self.isoldr->use_gpio);

	int region = (int)self.isoldr->region;
	if(region < 1 || region > (int)(sizeof(self.region_chk) >> 2)) {
		region = 1;
	}
	GUI_WidgetSetState(self.region_chk[region - 1], 1);
	isoLoader_toggleRegion(self.region_chk[region - 1]);

	if (self.isoldr->emu_vmu) {
		char num[8], fn[32];
		sprintf(num, "%03d", (int)self.isoldr->emu_vmu);
		GUI_TextEntrySetText(self.vmu_number, num);

		snprintf(fn, sizeof(fn), "vmu%03d.vmd", (int)self.isoldr->emu_vmu);
		char *dst_path = relativeFilename(fn);
		int dst_size = FileSize(dst_path);

		if (dst_size <= 0) {
			isoLoader_toggleVMU(self.vmu_shared);
		}
		else if(dst_size < 256 << 10) {
			isoLoader_toggleVMU(self.vmu_priv);
		}
		else {
			isoLoader_toggleVMU(self.vmu_priv_1mb);
		}
	} else {
		isoLoader_toggleVMU(self.vmu_disabled);
	}

	uint32 heap = self.isoldr->heap;

	if (heap <= HEAP_MODE_MAPLE) {
		GUI_WidgetSetState(self.heap[heap], 1);
		isoLoader_toggleHeap(self.heap[heap]);
	} else {
		char heap_str[12];
		char *hname;
		int hlen;
		snprintf(heap_str, sizeof(heap_str), "%08lx", heap);

		for (int i = HEAP_MODE_MAPLE; i < sizeof(self.heap) >> 2; i++) {
			if (!self.heap[i]) {
				break;
			}
			hname = (char *)GUI_ObjectGetName((GUI_Object *)self.heap[i]);
			hlen = strlen(hname);

			if (hlen < 8 || strncmp(hname + 2, heap_str, sizeof(heap_str)) == 0) {
				GUI_WidgetSetState(self.heap[i], 1);
				isoLoader_toggleHeap(self.heap[i]);
				if (hlen < 8) {
					GUI_TextEntrySetText(self.heap_memory_text, &heap_str[1]);
				}
				break;
			}
		}
	}

	GUI_WidgetSetState(self.os_chk[bin_type], 1);
	isoLoader_toggleOS(self.os_chk[bin_type]);

	GUI_WidgetSetState(self.alt_boot, !strcasecmp(self.isoldr->exec.file, ALT_BOOT_FILE) ? 1 : 0);

	if (strlen(self.isoldr->fs_dev) > 0 && strncmp(self.isoldr->fs_dev, "auto", 4)) {
		GUI_TextEntrySetText(self.device, self.isoldr->fs_dev);
	}
	else {
		GUI_TextEntrySetText(self.device, "auto");
	}

	/* Memory address (loader address) - platform overrides handled in isoldr_apply_preset */
	char memory_str[12];
	char *mname;
	int mlen, mi;
	snprintf(memory_str, sizeof(memory_str), "0x%08lx", (uint32)exec_addr);

	for (mi = 0; self.memory_chk[mi]; mi++) {
		mname = (char *)GUI_ObjectGetName((GUI_Object *)self.memory_chk[mi]);
		mlen = strlen(mname);

		if (!strncmp(mname, memory_str, sizeof(memory_str)) || mlen < 8) {
			GUI_WidgetSetState(self.memory_chk[mi], 1);
			isoLoader_toggleMemory(self.memory_chk[mi]);
			if (mlen < 8) {
				GUI_TextEntrySetText(self.memory_text, &memory_str[3]);
			}
			break;
		}
	}

	GUI_WidgetSetState(self.irq, self.isoldr->use_irq);
	GUI_WidgetSetState(self.boot_mode_chk[self.isoldr->boot_mode], 1);
	isoLoader_toggleBootMode(self.boot_mode_chk[self.isoldr->boot_mode]);

	for(int j = 0; j < sizeof(self.wpa) >> 2; ++j) {
		if (self.isoldr->patch_addr[j] != 0) {
			char pa_str[10], pv_str[10];
			snprintf(pa_str, sizeof(pa_str), "%08lx", self.isoldr->patch_addr[j]);
			snprintf(pv_str, sizeof(pv_str), "%08lx", self.isoldr->patch_value[j]);
			self.pa[j] = self.isoldr->patch_addr[j];
			self.pv[j] = self.isoldr->patch_value[j];
			GUI_TextEntrySetText(self.wpa[j], pa_str);
			GUI_TextEntrySetText(self.wpv[j], pv_str);
		}
		else {
			self.pa[j] = 0;
			self.pv[j] = 0;
		}
	}

	if(filename != NULL) {
		ds_printf("DS_OK: Applied %s\n", filename);
	}
	if(widget) {
		GUI_LabelSetText(self.preset_status, "Applied");
	}
	return filename ? 0 : -1;
}

static const char *setup_device_partitions(const char *dev_prefix, GUI_Widget *button, char *games_path_buf) {
	GUI_Callback *cb;
	char dev_path[16] = {0};
	char games_path[32] = {0};
	char *path_dup;
	char first_partition_found[16] = {0};

	for (int i = 0; i < 4; i++) {
		if (i == 0) {
			sprintf(dev_path, "/%s", dev_prefix);
		}
		else {
			sprintf(dev_path, "/%s%d", dev_prefix, i);
		}

		if (DirExists(dev_path)) {
			if (first_partition_found[0] == 0) {
				strcpy(first_partition_found, dev_path);
			}
			sprintf(games_path, "%s/games", dev_path);

			if (DirExists(games_path)) {
				path_dup = strdup(games_path);
				cb = GUI_CallbackCreate((GUI_CallbackFunction *)isoLoader_SwitchVolume,
										(GUI_CallbackFunction *)free, path_dup);
				if (cb) {
					GUI_ButtonSetClick(button, cb);
					GUI_ObjectDecRef((GUI_Object *) cb);
				}
				GUI_WidgetSetEnabled(button, 1);
				
				strcpy(games_path_buf, games_path);
				return games_path_buf;
			}
		}
	}

	/* No partition with 'games' was found. Use the first partition found, if any. */
	if (first_partition_found[0] != 0) {
		path_dup = strdup(first_partition_found);
		cb = GUI_CallbackCreate((GUI_CallbackFunction *)isoLoader_SwitchVolume,
								(GUI_CallbackFunction *)free, path_dup);
		if (cb) {
			GUI_ButtonSetClick(button, cb);
			GUI_ObjectDecRef((GUI_Object *) cb);
		}
		GUI_WidgetSetEnabled(button, 1);
	}

	return NULL;
}

static void *load_ffmpeg_modules_thd(void *param) {
    (void)param;
    loadFFmpegModules();
	self.ffmpeg_thd = NULL;
    return NULL;
}

void isoLoader_Init(App_t *app) {

	GUI_Widget *w, *b;
	GUI_Callback *cb;
	char *default_dir = NULL;
	char path_buffer[NAME_MAX];

	if(app != NULL) {
		(void)random();
		(void)random();

		memset(&self, 0, sizeof(self));

		self.app = app;
		self.current_dev = -1;
		self.current_item = -1;
		self.current_item_dir = -1;
		self.sector_size = 2048;

		self.btn_dev[APP_DEVICE_CD]  = APP_GET_WIDGET("btn_cd");
		self.btn_dev[APP_DEVICE_SD]  = APP_GET_WIDGET("btn_sd");
		self.btn_dev[APP_DEVICE_IDE] = APP_GET_WIDGET("btn_hdd");
		self.btn_dev[APP_DEVICE_PC]  = APP_GET_WIDGET("btn_pc");

		self.item_norm     = APP_GET_SURFACE("item-normal");
		self.item_focus    = APP_GET_SURFACE("item-focus");
		self.item_selected = APP_GET_SURFACE("item-selected");

		self.btn_dev_norm[APP_DEVICE_CD]  = APP_GET_SURFACE("btn_cd_norm");
		self.btn_dev_over[APP_DEVICE_CD]  = APP_GET_SURFACE("btn_cd_over");
		
		self.btn_dev_norm[APP_DEVICE_SD]  = APP_GET_SURFACE("btn_sd_norm");
		self.btn_dev_over[APP_DEVICE_SD]  = APP_GET_SURFACE("btn_sd_over");
		
		self.btn_dev_norm[APP_DEVICE_IDE] = APP_GET_SURFACE("btn_hdd_norm");
		self.btn_dev_over[APP_DEVICE_IDE] = APP_GET_SURFACE("btn_hdd_over");
		
		self.btn_dev_norm[APP_DEVICE_PC]  = APP_GET_SURFACE("btn_pc_norm");
		self.btn_dev_over[APP_DEVICE_PC]  = APP_GET_SURFACE("btn_pc_over");

		self.default_cover = self.current_cover = APP_GET_SURFACE("cover");

		self.pages    = APP_GET_WIDGET("pages");
		self.settings = APP_GET_WIDGET("settings");
		self.games    = APP_GET_WIDGET("games");
		self.link     = APP_GET_WIDGET("link");
		self.extensions = APP_GET_WIDGET("extensions");

		self.filebrowser  = APP_GET_WIDGET("file_browser");
		self.cover_widget = APP_GET_WIDGET("cover_image");
		self.title        = APP_GET_WIDGET("game_title");
		self.title2       = APP_GET_WIDGET("game_title2");
		self.btn_run      = APP_GET_WIDGET("run_iso");
		self.run_pane     = APP_GET_WIDGET("run-panel");
		
		self.preset        = APP_GET_WIDGET("preset-checkbox");
		self.dma           = APP_GET_WIDGET("dma-checkbox");
		self.alt_read      = APP_GET_WIDGET("alt-read-checkbox");
		self.cdda          = APP_GET_WIDGET("cdda-checkbox");
		self.irq           = APP_GET_WIDGET("irq-checkbox");
		self.low           = APP_GET_WIDGET("low-checkbox");
		self.fastboot      = APP_GET_WIDGET("fastboot-checkbox");

		self.vmu_disabled  = APP_GET_WIDGET("vmu-checkbox");
		self.vmu_number    = APP_GET_WIDGET("vmu-number");
		self.vmu_shared    = APP_GET_WIDGET("vmu-shared-checkbox");
		self.vmu_priv      = APP_GET_WIDGET("vmu-priv-checkbox");
		self.vmu_priv_1mb  = APP_GET_WIDGET("vmu-priv-1mb-checkbox");
		self.screenshot    = APP_GET_WIDGET("screenshot-checkbox");
		self.alt_boot      = APP_GET_WIDGET("alt-boot-checkbox");
		self.use_gpio      = APP_GET_WIDGET("gpio-checkbox");
		self.test_mode     = APP_GET_WIDGET("test-mode-checkbox");

		w = APP_GET_WIDGET("region-panel");
		for(int i = 0; i < sizeof(self.region_chk) >> 2; i++) {
			self.region_chk[i] = GUI_ContainerGetChild(w, i);
		}

		self.options_panel	  = APP_GET_WIDGET("options-panel");
		self.wpa[0]	          = APP_GET_WIDGET("pa1-text");
		self.wpa[1]	          = APP_GET_WIDGET("pa2-text");
		self.wpv[0]	          = APP_GET_WIDGET("pv1-text");
		self.wpv[1]	          = APP_GET_WIDGET("pv2-text");

		self.icosizebtn[0]	  = APP_GET_WIDGET("32x32");
		self.icosizebtn[1]	  = APP_GET_WIDGET("64x64");
		self.icosizebtn[2]	  = APP_GET_WIDGET("128x128");
		self.icosizebtn[3]	  = APP_GET_WIDGET("256x256");
		self.icosizebtn[4]	  = APP_GET_WIDGET("512x512");
		self.icoformatbtn[0]  = APP_GET_WIDGET("icon-format-png");
		self.icoformatbtn[1]  = APP_GET_WIDGET("icon-format-pvr");
		self.rotate180	      = APP_GET_WIDGET("rotate-link");
		self.linktext	      = APP_GET_WIDGET("link-text");
		self.btn_hidetext     = APP_GET_WIDGET("hide-name");
		self.save_link_btn    = APP_GET_WIDGET("save-link-btn");
		self.save_link_txt    = APP_GET_WIDGET("save-link-txt");
		self.wlnkico	      = APP_GET_WIDGET("link-icon");
		self.stdico           = APP_GET_SURFACE("stdico");

		self.memory_text = APP_GET_WIDGET("boot-memory-text");
		self.heap_memory_text = APP_GET_WIDGET("heap-memory-text");
		self.preset_status = APP_GET_WIDGET("preset_status");
		self.input_map_btn = APP_GET_WIDGET("input-map-btn");
		if(self.input_map_btn && hardware_sys_mode(NULL) == HW_TYPE_RETAIL) {
			GUI_WidgetSetEnabled(self.input_map_btn, 0);
		}

		w = APP_GET_WIDGET("async-panel");
		self.async[0] = GUI_ContainerGetChild(w, 1);
		int sz = (sizeof(self.async) >> 2) - 1;

		for(int i = 0; i < sz; i++) {

			b = GUI_ContainerGetChild(w, i + 2);
			int val = atoi( GUI_LabelGetText( GUI_ButtonGetCaption(b) ) );

			self.async[(val - 1) < sz ? val : sz] = b;
		}

		self.async_label   = APP_GET_WIDGET("async-label");
		self.device        = APP_GET_WIDGET("device");
		self.fw_browser    = APP_GET_WIDGET("fw_browser");

		char fw_dir[128];
		sprintf(fw_dir, "%s/firmware/isoldr", getenv("PATH"));
		GUI_FileManagerChangeDir(self.fw_browser, fw_dir, 0);

		w = APP_GET_WIDGET("switch-panel");

		for(int i = 0; i < (sizeof(self.options_switch) >> 2); i++) {
			self.options_switch[i] = GUI_ContainerGetChild(w, i);
		}

		w = APP_GET_WIDGET("boot-mode-panel");
		
		for(int i = 0; i < (sizeof(self.boot_mode_chk) >> 2); i++) {
			self.boot_mode_chk[i] = GUI_ContainerGetChild(w, i);
		}

		w = APP_GET_WIDGET("heap-memory-panel");
		
		for(int i = 0, j = 0; i <= GUI_ContainerGetCount(w); i++) {

			b = GUI_ContainerGetChild(w, i);

			if(GUI_WidgetGetType(b) == WIDGET_TYPE_BUTTON) {
				self.heap[j++] = b;
				if(j == sizeof(self.heap) / 4)
					break;
			}
		}

		w = APP_GET_WIDGET("cdda-mode-src-panel");

		for(int i = 0; i < (sizeof(self.cdda_mode_src) >> 2); i++) {
			self.cdda_mode_src[i] = GUI_ContainerGetChild(w, i + 1);
		}

		w = APP_GET_WIDGET("cdda-mode-dst-panel");

		for(int i = 0; i < (sizeof(self.cdda_mode_dst) >> 2); i++) {
			self.cdda_mode_dst[i] = GUI_ContainerGetChild(w, i + 1);
		}

		w = APP_GET_WIDGET("cdda-mode-pos-panel");

		for(int i = 0; i < (sizeof(self.cdda_mode_pos) >> 2); i++) {
			self.cdda_mode_pos[i] = GUI_ContainerGetChild(w, i + 1);
		}

		w = APP_GET_WIDGET("cdda-mode-ch-panel");

		for(int i = 0; i < (sizeof(self.cdda_mode_ch) >> 2); i++) {
			self.cdda_mode_ch[i] = GUI_ContainerGetChild(w, i + 1);
		}

		self.cdda_shift = APP_GET_WIDGET("cdda-shift-checkbox");

		w = APP_GET_WIDGET("os-panel");

		for(int i = 0; i < (sizeof(self.os_chk) >> 2); i++) {
			self.os_chk[i] = GUI_ContainerGetChild(w, i + 1);
		}

		w = APP_GET_WIDGET("boot-memory-panel");

		for(int i = 0, j = 0; i < GUI_ContainerGetCount(w); i++) {
			b = GUI_ContainerGetChild(w, i);

			if(GUI_WidgetGetType(b) == WIDGET_TYPE_BUTTON) {
				self.memory_chk[j++] = b;
				if(j == sizeof(self.memory_chk) / 4) {
					break;
				}
			}
		}

		if(!is_custom_bios()/*DirExists("/cd")*/) {
			
			cb = GUI_CallbackCreate((GUI_CallbackFunction *)isoLoader_SwitchVolume, NULL, "/cd");

			if(cb) {
				GUI_ButtonSetClick(self.btn_dev[APP_DEVICE_CD], cb);
				GUI_ObjectDecRef((GUI_Object *) cb);
			}
			
			GUI_WidgetSetEnabled(self.btn_dev[APP_DEVICE_CD], 1);
		} 
		
		if(setup_device_partitions("sd", self.btn_dev[APP_DEVICE_SD], path_buffer)) {
			default_dir = path_buffer;
		}

		if(setup_device_partitions("ide", self.btn_dev[APP_DEVICE_IDE], path_buffer)) {
			default_dir = path_buffer;
		}

		if(DirExists("/pc")) {

			cb = GUI_CallbackCreate((GUI_CallbackFunction *)isoLoader_SwitchVolume, NULL, "/pc");

			if(cb) {
				GUI_ButtonSetClick(self.btn_dev[APP_DEVICE_PC], cb);
				GUI_ObjectDecRef((GUI_Object *) cb);
			}
			GUI_WidgetSetEnabled(self.btn_dev[APP_DEVICE_PC], 1);
		}

		/* Checking for arguments from a executor */
		if(app->args != NULL) {
			char *name = getFilePath(app->args);

			if(name) {
				isoLoader_SwitchVolume(name);
				free(name);
			}
			self.have_args = true;
		}
		else {
			self.have_args = false;

			if(default_dir) {
				isoLoader_SwitchVolume(default_dir);
			}
		}

		isoLoader_DefaultPreset();
		w =  APP_GET_WIDGET("version");

		if(w) {
			char vers[32];
			snprintf(vers, sizeof(vers), "v%s", app->ver);
			GUI_LabelSetText(w, vers);
		}

		if(strncmp(getenv("PATH"), "/sd", 3)) {
			self.ffmpeg_thd = thd_create(0, load_ffmpeg_modules_thd, NULL);
		}
		
		self.thd_running = 1;
		self.select_new = 0;
		self.select_id = 0;
		mutex_init(&self.select_mutex, MUTEX_TYPE_NORMAL);
		cond_init(&self.select_cond);
		self.select_thd = thd_create(0, selectFile_worker, NULL);
	}
	else {
		ds_printf("DS_ERROR: %s: Attempting to call %s is not by the app initiate.\n", 
					lib_get_name(), __func__);
	}
}

static void release_resources(void) {
	StopCDDATrack();
	stopFFplayPlayback();

	if(self.select_thd) {
		mutex_lock(&self.select_mutex);
		self.thd_running = 0;
		cond_signal(&self.select_cond);
		mutex_unlock(&self.select_mutex);
		thd_join(self.select_thd, NULL);
		self.select_thd = NULL;
	}

	if(self.ffmpeg_thd) {
		thd_join(self.ffmpeg_thd, NULL);
		self.ffmpeg_thd = NULL;
	}

	unloadFFmpegModules();
}

void isoLoader_Shutdown(App_t *app) {
	(void)app;
	release_resources();

	mutex_destroy(&self.select_mutex);
	cond_destroy(&self.select_cond);

	if(self.isoldr) {
		free(self.isoldr);
	}
}

void isoLoader_EditInputMap(GUI_Widget *widget) {
	App_t *app;
	char args[NAME_MAX];
	char full_title[GAME_TITLE_LEN];
	char *map_path;
	const char *kind;
	const char *title;
	const char *title2;
	int i;
	int wrote;

	(void)widget;
	if(!self.filename[0]) {
		return;
	}

	for(i = 0; i < (int)sizeof(self.md5); i++) {
		if(self.md5[i]) {
			break;
		}
	}
	if(i == (int)sizeof(self.md5)) {
		ds_printf("DS_ERROR: No image hash for input map\n");
		return;
	}

	map_path = isoldr_make_input_map_filename(self.md5);
	if(!map_path || !map_path[0]) {
		return;
	}

	kind = (self.image_type == IMAGE_TYPE_ROM_NAOMI) ? "jvs" : "pad";
	title = self.title ? GUI_LabelGetText(self.title) : NULL;
	title2 = self.title2 ? GUI_LabelGetText(self.title2) : NULL;
	if(title && title[0] && title2 && title2[0] && title2[0] != ' ') {
		snprintf(full_title, sizeof(full_title), "%s %s", title, title2);
		title = full_title;
	}
	if(!title || !title[0]) {
		title = self.filename;
	}

	wrote = snprintf(args, sizeof(args), "%s|%s|%s|%s",
		kind, map_path, self.app->name, title);
	if(wrote < 0 || wrote >= (int)sizeof(args)) {
		ds_printf("DS_ERROR: Input map arguments do not fit\n");
		return;
	}

	app = GetAppByName("MIE JVS");
	if(!app) {
		ds_printf("DS_ERROR: MIE JVS app not found\n");
		return;
	}

	StopCDDATrack();
	stopFFplayPlayback();
	CloseApp(self.app, 0);
	OpenApp(app, args);
}

void isoLoader_Exit(GUI_Widget *widget) {

	(void)widget;
	App_t *app = NULL;
	release_resources();

	if(self.have_args == true) {

		app = GetAppByName("File Manager");

		if(!app || !(app->state & APP_STATE_LOADED)) {
			app = GetAppByName("Arcade");
		}

		if(!app || !(app->state & APP_STATE_LOADED)) {
			app = NULL;
		}
	}
	if(!app) {
		OpenMainApp();
	}
	else {
		OpenApp(app, NULL);
	}
}
