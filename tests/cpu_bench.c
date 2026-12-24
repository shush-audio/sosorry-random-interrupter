// CPU / real-time safety audit for SoSorry.clap:
//  - ns/frame and realtime CPU% at block sizes 64..1024, all three trigger modes
//  - malloc/calloc/realloc/free interposition counts during steady-state processing
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include "clap/clap.h"

// ---- allocation interposition (audio-thread allocation audit) ----
static atomic_long gAllocs = 0;
static atomic_int gCounting = 0;
static __thread int gInHook = 0;
static void* (*real_malloc)(size_t);
static void* (*real_calloc)(size_t, size_t);
static void* (*real_realloc)(void*, size_t);
static void (*real_free)(void*);
static void init_real(void)
{
  if (!real_malloc)
  {
    gInHook = 1;
    real_malloc = dlsym(RTLD_NEXT, "malloc");
    real_calloc = dlsym(RTLD_NEXT, "calloc");
    real_realloc = dlsym(RTLD_NEXT, "realloc");
    real_free = dlsym(RTLD_NEXT, "free");
    gInHook = 0;
  }
}
static void count_alloc(void) { if (atomic_load(&gCounting) && !gInHook) atomic_fetch_add(&gAllocs, 1); }
void* malloc(size_t n) { init_real(); count_alloc(); return real_malloc(n); }
void* calloc(size_t a, size_t b) { init_real(); count_alloc(); return real_calloc(a, b); }
void* realloc(void* p, size_t n) { init_real(); count_alloc(); return real_realloc(p, n); }
void free(void* p) { init_real(); count_alloc(); real_free(p); }

// ---- minimal host ----
static bool host_is_thread_main(void) { return true; }
static const void* host_get_extension(const clap_host_t* h, const char* id) { return NULL; }
static void host_request_restart(const clap_host_t* h) {}
static void host_request_process(const clap_host_t* h) {}
static void host_request_callback(const clap_host_t* h) {}

static clap_event_param_value_t gEv[4];
static const clap_event_header_t* gEvPtr[4];
static int gNumEv = 0;
static void queue_param(uint32_t id, void* cookie, double value)
{
  clap_event_param_value_t* ev = &gEv[gNumEv];
  memset(ev, 0, sizeof(*ev));
  ev->header.size = sizeof(*ev);
  ev->header.type = CLAP_EVENT_PARAM_VALUE;
  ev->header.space_id = CLAP_CORE_EVENT_SPACE_ID;
  ev->param_id = id; ev->cookie = cookie; ev->value = value;
  gEvPtr[gNumEv] = &ev->header;
  gNumEv++;
}
static uint32_t ev_size(const clap_input_events_t* l) { return (uint32_t)gNumEv; }
static const clap_event_header_t* ev_get(const clap_input_events_t* l, uint32_t i) { return gEvPtr[i]; }
static clap_input_events_t gInEvents = { NULL, ev_size, ev_get };

static double now_ns(void)
{
  struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1e9 + ts.tv_nsec;
}

int main(int argc, char** argv)
{
  const char* path = argv[1];
  void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!lib) { printf("FAIL dlopen: %s\n", dlerror()); return 1; }
  clap_plugin_entry_t* entry = (clap_plugin_entry_t*)dlsym(lib, "clap_entry");
  if (!entry || !entry->init(path)) { printf("FAIL entry\n"); return 1; }
  const clap_plugin_factory_t* f = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  const clap_plugin_descriptor_t* desc = f->get_plugin_descriptor(f, 0);

  clap_host_t host = {0};
  host.clap_version = (clap_version_t)CLAP_VERSION_INIT;
  host.name = "SoSorryBench"; host.vendor = "test"; host.url = "https://example.com"; host.version = "1.0";
  host.get_extension = host_get_extension;
  host.request_restart = host_request_restart;
  host.request_process = host_request_process;
  host.request_callback = host_request_callback;

  const clap_plugin_t* p = f->create_plugin(f, &host, desc->id);
  if (!p || !p->init(p)) { printf("FAIL create/init\n"); return 1; }

  const clap_plugin_params_t* params = (const clap_plugin_params_t*)p->get_extension(p, CLAP_EXT_PARAMS);
  void* modeCookie = NULL;
  if (params)
  {
    clap_param_info_t info;
    if (params->get_info(p, 0, &info)) modeCookie = info.cookie;
  }

  const double SR = 48000;
  const int sizes[] = {64, 128, 256, 512, 1024};
  const char* modes[] = {"FREE", "SYNC", "POISSON"};
  float inL[1024], inR[1024], outL[1024], outR[1024];
  float* inBufs[2] = {inL, inR};
  float* outBufs[2] = {outL, outR};

  printf("%-8s %-6s %10s %10s %9s %12s\n", "mode", "block", "ns/frame", "CPU%RT", "blocks", "allocs");
  int fail = 0;
  for (int m = 0; m < 3; m++)
  {
    for (int si = 0; si < 5; si++)
    {
      const int N = sizes[si];
      if (!p->activate(p, SR, N, N)) { printf("FAIL activate\n"); return 1; }
      if (!p->start_processing(p)) { printf("FAIL start\n"); return 1; }

      gNumEv = 0;
      queue_param(0, modeCookie, m * 0.5); // enum normalized: 0, .5, 1

      clap_audio_buffer_t ain = {inBufs, NULL, 2, 0, 0};
      clap_audio_buffer_t aout = {outBufs, NULL, 2, 0, 0};
      const int totalFrames = 480000; // 10 s
      const int blocks = totalFrames / N;
      const int warmup = 200;
      double t0 = 0; long allocs0 = 0;
      int measured = 0; double elapsed = 0;
      for (int b = 0; b < blocks + warmup; b++)
      {
        for (int i = 0; i < N; i++) { inL[i] = 0.1f * sinf(0.05f * (b * N + i)); inR[i] = inL[i]; }
        memset(outL, 0, N * sizeof(float)); memset(outR, 0, N * sizeof(float));
        clap_process_t proc = {0};
        proc.steady_time = b * N;
        proc.frames_count = N;
        proc.audio_inputs = &ain; proc.audio_inputs_count = 1;
        proc.audio_outputs = &aout; proc.audio_outputs_count = 1;
        if (b == 0) { proc.in_events = &gInEvents; }
        if (b == warmup) { t0 = now_ns(); allocs0 = atomic_load(&gAllocs); atomic_store(&gCounting, 1); }
        clap_process_status st = p->process(p, &proc);
        if (b >= warmup)
        {
          if (b == blocks + warmup - 1) { elapsed = now_ns() - t0; atomic_store(&gCounting, 0); measured = blocks; }
          if (st == CLAP_PROCESS_ERROR) { printf("FAIL process\n"); fail = 1; }
          for (int i = 0; i < N; i++)
            if (!isfinite(outL[i]) || !isfinite(outR[i])) { printf("FAIL non-finite\n"); fail = 1; }
        }
        if (b == 0) gNumEv = 0;
      }
      long allocs = atomic_load(&gAllocs) - allocs0;
      double nsPerFrame = elapsed / (measured * (double)N);
      double cpuRT = nsPerFrame * SR / 1e9 * 100.0;
      printf("%-8s %-6d %10.1f %9.2f%% %9d %12ld\n", modes[m], N, nsPerFrame, cpuRT, measured, allocs);
      if (allocs > 0) fail = 1;
      p->stop_processing(p);
      p->deactivate(p);
    }
  }
  p->destroy(p);
  entry->deinit();
  dlclose(lib);
  printf(fail ? "CPU AUDIT FAIL\n" : "CPU AUDIT PASS (zero steady-state allocations)\n");
  return fail;
}