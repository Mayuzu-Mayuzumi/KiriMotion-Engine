// SPDX-License-Identifier: MPL-2.0
// Bounded startup diagnostics. Call under the session log lock.
// Never forward arbitrary input strings, resource paths or script text.
#ifndef KM_STARTUP_TRACE_H
#define KM_STARTUP_TRACE_H
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <inttypes.h>

typedef struct {
    FILE *out;
    uint64_t origin;
    unsigned seq, reads, differences, errors;
    const char *script, *first_error, *first_script, *last_error, *last_script;
} KMStartupTrace;

static uint64_t km_trace_ms(void) {
    struct timespec t = {0};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Event names and script labels are internal constants. The value is numeric.
static void km_trace_event(KMStartupTrace *t, const char *event, long long value) {
    if (!t->out || t->seq >= 160) return;
    if (++t->seq == 160) { event = "event_limit"; value = 160; }
    fprintf(t->out, "#%u +%" PRIu64 "ms script=%s event=%s value=%lld\n",
            t->seq, km_trace_ms() - t->origin, t->script, event, value);
    fflush(t->out);
}

static void km_trace_begin(KMStartupTrace *t, FILE *out) {
    *t = (KMStartupTrace){.out=out, .origin=km_trace_ms(), .script="unknown"};
    km_trace_event(t, "session", 1);
}

static void km_trace_error(KMStartupTrace *t, const char *kind) {
    if (!t->errors++) {
        t->first_error = kind;
        t->first_script = t->script;
    }
    t->last_error = kind;
    t->last_script = t->script;
    km_trace_event(t, kind, 0);
}

static int km_prefix(const char *s, const char *prefix) {
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

static const char *km_script_label(const char *s) {
    size_t n = strcspn(s, " ");
    if (n == 11 && !memcmp(s,"startup.tjs",11)) return "startup";
    if (n == 14 && !memcmp(s,"initialize.tjs",14)) return "initialize";
    return "other";
}

static void km_trace_line(KMStartupTrace *t, const char *s) {
    if (!t->out || !s) return;
    const char *bin = "KIRIMOTION_SCRIPT binary-open: ";
    const char *txt = "KIRIMOTION_SCRIPT text-open: ";
    const char *ready = "KIRIMOTION_SCRIPT text-ready: ";
    const char *bytecode = "KIRIMOTION_SCRIPT bytecode-result: ";
    const char *load = "Loading startup script: ";
    unsigned bytes, logical, entries, segments;
    char status[16];
    if (km_prefix(s,load)) {
        const char *leaf = s + strlen(load);
        for (const char *p=leaf; *p; ++p)
            if (*p=='/' || *p=='>' || *p=='\\') leaf=p+1;
        t->script = km_script_label(leaf);
        km_trace_event(t,"load_request",0);
    } else if (sscanf(s," (info) Done. (contains %9u file(s), %9u segment(s))",
                      &entries,&segments)==2) {
        km_trace_event(t,"index_files",entries);
        km_trace_event(t,"index_segments",segments);
    } else if (km_prefix(s,bin) || km_prefix(s,txt) || km_prefix(s,ready)) {
        const char *prefix = km_prefix(s,bin) ? bin : km_prefix(s,txt) ? txt : ready;
        const char *name = s+strlen(prefix);
        t->script = km_script_label(name);
        const char *number = strchr(name,' ');
        long long count = number && sscanf(number, prefix==bin ? " bytes=%9u" : " units=%9u",
                                           &bytes)==1 ? (long long)bytes : -1;
        if (prefix==txt) count = 0;
        km_trace_event(t,prefix==bin ? "binary_bytes" : prefix==txt ? "text_open" : "text_ready_units",count);
    } else if (km_prefix(s,bytecode)) {
        t->script = km_script_label(s + strlen(bytecode));
        const char *field = strchr(s + strlen(bytecode),' ');
        if (field && !strcmp(field," recognized=true")) km_trace_event(t,"bytecode",1);
        if (field && !strcmp(field," recognized=false")) km_trace_event(t,"bytecode",0);
    } else if (km_prefix(s,"KIRIMOTION_TEXT selected=")) {
        const char *encoding = s + strlen("KIRIMOTION_TEXT selected=");
        const char *options[] = {"ASCII","UTF-8","UTF-16BE","UTF-16LE","CP932","ISO-8859-13","WINDOWS-1252"};
        const char *label = "other";
        for (size_t i=0; i<sizeof(options)/sizeof(*options); ++i)
            if (!strcmp(options[i],encoding)) label=options[i];
        char event[48];
        snprintf(event,sizeof(event),"selected_%s",label);
        km_trace_event(t,event,0);
    } else if (sscanf(s,"KIRIMOTION_XP3 full-read bytes=%9u adlr=%15s",&bytes,status)==2) {
        ++t->reads;
        int differs = !strcmp(status,"different");
        if (differs) ++t->differences;
        km_trace_event(t, differs ? "adlr_different_bytes" :
                       !strcmp(status,"match") ? "adlr_match_bytes" : "adlr_unknown_bytes",bytes);
    } else if (sscanf(s,"KIRIMOTION_TEXT length-detail units=%9u logical=%9u",&bytes,&logical)==2) {
        km_trace_event(t,"decoded_units",bytes);
        km_trace_event(t,"logical_units",logical);
        if (strstr(s," nul=embedded")) km_trace_error(t,"embedded_nul");
    } else if (!strcmp(s,"KIRIMOTION_SCRIPT text-length-mismatch")) {
        km_trace_error(t,"length_mismatch");
    } else if (km_prefix(s,"KIRIMOTION_TEXT strict-conversion-failed")) {
        km_trace_error(t,"conversion_failed");
    } else if (km_prefix(s,"startup.tjs failed:")) {
        t->script = "startup";
        km_trace_error(t,"startup_failed");
        t->script = "unknown";
    } else if (!strcmp(s,"ShioriKrkr: startup failed")) {
        km_trace_event(t,"engine_start_failed",0);
    }
}

static void km_trace_finish(KMStartupTrace *t, int result) {
    if (!t->out) return;
    fprintf(t->out,"RESULT rc=%d elapsed_ms=%" PRIu64 " reads=%u adlr_different=%u "
            "error_events=%u first=%s/%s last=%s/%s\n",result,km_trace_ms()-t->origin,
            t->reads,t->differences,t->errors,t->first_script?t->first_script:"-",
            t->first_error?t->first_error:"-",t->last_script?t->last_script:"-",
            t->last_error?t->last_error:"-");
    fflush(t->out);
}
#endif
