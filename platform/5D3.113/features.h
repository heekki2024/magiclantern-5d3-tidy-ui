#include "all_features.h"

#undef FEATURE_IMAGE_REVIEW_PLAY // Not needed, one can press Zoom right away
#undef FEATURE_QUICK_ZOOM // Canon has it
#undef FEATURE_QUICK_ERASE // Canon has it
#undef FEATURE_IMAGE_EFFECTS // None working
#undef FEATURE_MOVIE_REC_KEY // Canon has it
#undef FEATURE_NITRATE // needs polishing for nightly builds
#undef FEATURE_NITRATE_WAV_RECORD // Not implemented
#undef FEATURE_AF_PATTERNS // Canon has it
#undef FEATURE_MLU_HANDHELD // Not needed, Canon's silent mode is much better
#undef FEATURE_SHUTTER_LOCK // Canon has a dedicated button for it
#undef FEATURE_FLASH_TWEAKS // No built-in flash
#undef FEATURE_FLASH_NOFLASH

#define FEATURE_ZOOM_TRICK_5D3 // Not reliable
//~ #define FEATURE_REMEMBER_LAST_ZOOM_POS_5D3 // Too many conflicts with other features
#undef FEATURE_IMAGE_POSITION

//~ #define FEATURE_VIDEO_HACKS


#undef FEATURE_VOICE_TAGS // No sound recorded

#define FEATURE_LV_FOCUS_BOX_SNAP_TO_X5_RAW

#define FEATURE_UNMOUNT_SD_CARD

#define FEATURE_TIDY_MENU // restyled settings menu; comment out to get the original one
#define FEATURE_TIDY_LVINFO // restyled info bars in movie mode; comment out to get the original ones
#define FEATURE_TIDY_PHOTO_BARS // same info bars in photo mode (requires FEATURE_TIDY_LVINFO)
#define FEATURE_TIDY_RAW_PREVIEW // 3:2 raw video: real-time preview on the entire screen, under see-through info bars (requires FEATURE_TIDY_LVINFO)
#define FEATURE_TIDY_LV_MENU // restyled transparent menu (over LiveView)
#define FEATURE_TIDY_FILE_MAN // restyled file list in the File Manager (requires FEATURE_TIDY_MENU)
#define FEATURE_TIDY_NOTIFY // restyled notifications
#define FEATURE_TIDY_GRAPHS // restyled spotmeter and audio meters; histogram text above the graph
#define FEATURE_TIDY_VERTICAL // camera held vertically: info bars and graphs are drawn upright in LiveView (requires FEATURE_TIDY_LVINFO and FEATURE_TIDY_GRAPHS)

//~ #define FEATURE_JUNKIE_MENU
