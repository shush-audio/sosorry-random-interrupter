#define PLUG_NAME "SoSorry"
#define PLUG_MFR "Shush Audio"
#define PLUG_AUTHOR "Skey"
#define PLUG_VERSION_HEX 0x00010101
#define PLUG_VERSION_STR "1.1.1"
#define PLUG_VERSION_WIN 1,1,1,0
#define PLUG_UNIQUE_ID 'SoSy'
#define PLUG_MFR_ID 'Ssry'
#define PLUG_URL_STR "https://github.com/shush-audio/sosorry-random-interrupter"
#define PLUG_EMAIL_STR "hello@sosorry.audio"
#define PLUG_COPYRIGHT_STR "Copyright 2026 Skey and SoSorry contributors"
#define PLUG_CLASS_NAME SoSorry

#define BUNDLE_NAME "SoSorry"
// Preserve the existing CLAP ID and bundle identifiers across branding changes.
#define BUNDLE_MFR "SoSorry"
#define BUNDLE_DOMAIN "com"

#define SHARED_RESOURCES_SUBPATH "SoSorry"

#define PLUG_CHANNEL_IO "1-1 2-2"

#define PLUG_LATENCY 0
#define PLUG_TYPE 0
#define PLUG_DOES_MIDI_IN 0
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 1
#define PLUG_HAS_UI 1
#define PLUG_WIDTH 910
#define PLUG_HEIGHT 480
#define PLUG_FPS 60
#define PLUG_SHARED_RESOURCES 0
#ifdef _WIN32
#define PLUG_HOST_RESIZE 1
#else
#define PLUG_HOST_RESIZE 0
#endif

#define AUV2_ENTRY SoSorry_Entry
#define AUV2_ENTRY_STR "SoSorry_Entry"
#define AUV2_FACTORY SoSorry_Factory
#define AUV2_VIEW_CLASS SoSorry_View
#define AUV2_VIEW_CLASS_STR "SoSorry_View"

#define AAX_TYPE_IDS 'SSF1', 'SSF2'
#define AAX_TYPE_IDS_AUDIOSUITE 'SSA1', 'SSA2'
#define AAX_PLUG_MFR_STR PLUG_MFR
#define AAX_PLUG_NAME_STR "SoSorry\nSOSY"
#define AAX_PLUG_CATEGORY_STR "Effect"
#define AAX_DOES_AUDIOSUITE 0

#define VST3_SUBCATEGORY "Fx"

#define CLAP_MANUAL_URL PLUG_URL_STR
#define CLAP_SUPPORT_URL PLUG_URL_STR "/issues"
#define CLAP_DESCRIPTION "Random interrupter: scheduled noises, crackles and samples"
#define CLAP_FEATURES "audio-effect", "stereo"

#define APP_NUM_CHANNELS 2
#define APP_N_VECTOR_WAIT 0
#define APP_MULT 1
#define APP_COPY_AUV3 0
#define APP_SIGNAL_VECTOR_SIZE 64

#define ROBOTO_FN "Roboto-Regular.ttf"
