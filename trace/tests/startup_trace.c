// SPDX-License-Identifier: MPL-2.0
#include "StartupTrace.h"
#include <assert.h>

int main(void) {
    FILE *out = tmpfile();
    assert(out);
    KMStartupTrace t;
    km_trace_begin(&t,out);
    km_trace_line(&t,"Loading startup script: file://private/sensitive/data.xp3>startup.tjs");
    km_trace_line(&t,"KIRIMOTION_XP3 full-read bytes=32 adlr=different");
    assert(t.errors == 0 && t.differences == 1);
    km_trace_line(&t,"KIRIMOTION_SCRIPT binary-open: startup.tjs bytes=32");
    km_trace_line(&t,"KIRIMOTION_SCRIPT text-open: startup.tjs");
    km_trace_line(&t,"KIRIMOTION_TEXT length-detail units=32 logical=8 nul=embedded");
    km_trace_line(&t,"KIRIMOTION_SCRIPT text-length-mismatch");
    km_trace_line(&t,"startup.tjs failed: sensitive message");
    km_trace_line(&t,"KIRIMOTION_SCRIPT binary-open: initialize.tjs bytes=24");
    km_trace_line(&t,"KIRIMOTION_SCRIPT text-open: initialize.tjs");
    km_trace_line(&t,"KIRIMOTION_TEXT strict-conversion-failed");
    km_trace_finish(&t,3);
    assert(!strcmp(t.first_script,"startup") && !strcmp(t.last_script,"initialize"));
    km_trace_begin(&t,out);
    km_trace_line(&t, NULL);
    km_trace_line(&t,"KIRIMOTION_SCRIPT text-ready: sensitive.tjs units=10");
    km_trace_line(&t,"KIRIMOTION_XP3 full-read bytes=70 adlr=match");
    for (int i=0; i<300; ++i) km_trace_line(&t,"KIRIMOTION_SCRIPT text-open: sensitive.tjs");
    assert(t.seq==160 && !t.errors && t.reads==1);
    km_trace_finish(&t,0);
    rewind(out);
    char buf[32768]={0};
    assert(fread(buf,1,sizeof(buf)-1,out)>0 && feof(out));
    assert(!strstr(buf,"sensitive") && !strstr(buf,"private"));
    assert(strstr(buf,"script=startup event=adlr_different_bytes value=32"));
    assert(strstr(buf,"first=startup/embedded_nul last=initialize/conversion_failed"));
    assert(strstr(buf,"event=event_limit") && strstr(buf,"RESULT rc=0"));
    assert(strstr(buf,"script=other event=text_ready_units value=10"));
    fclose(out);
    puts("PASS: structured events, warning vs error, fallback, redaction, bounds");
}
