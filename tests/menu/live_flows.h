// SPDX-License-Identifier: GPL-3.0-or-later
// Drive real Live page and action policy with a deterministic transport.
// tests/live separately exercises the production socket with the Python client.
static bool active_live,accepted,push_allowed,worker_started,under_pressure;
static int permit_live;
void live_allow_push(bool allow) {push_allowed=allow;}
bool live_push_allowed(void) {return push_allowed;}
bool live_worker_start(uint32_t now) {assert(!worker_started);return worker_started=true;}
void live_worker_stop(void) {worker_started=false;}
void live_worker_step(uint32_t now,const char *json,bool (*action)(const char *),bool pressure)
{
    assert(worker_started);
    under_pressure=pressure;
    live_tick(now,json,action);
}
bool live_qa(void) {return active_live && permit_live==2;}
static const char *request;
static char reply[651];
static uint32_t opened;
bool live_active(void) {return active_live;}
bool live_control(void) {return active_live && permit_live;}
const char *live_code(void) {pending_code=1;return live_active() ? "REDACTED-EXAMPLE0-EXAMPLE1-EXAMPLE2" : "";}
void live_close(void) {active_live=push_allowed=false;permit_live=0;}
bool live_open(const uint8_t ip[4],const uint8_t mask[4],int control,uint32_t now)
{
    assert(!active_live && ip[0]==192 && mask[0]==255);
    opened=now;permit_live=control;
    return active_live=true;
}
void live_tick(uint32_t now,const char *json,bool (*action)(const char *))
{
    if (now-opened>=LIVE_SESSION_MS) { live_close();return; }
    assert(json && strlen(json)<=650 && !strstr(json,"REDACTED") && !strstr(json,"Desktop"));
    assert(!strstr(json,"192.168") && !strstr(json,"secret"));
    strcpy(reply,json);
    accepted=request && permit_live && action(request);
    request=NULL;
}
static LiveWindow reported={.fps=60,.window=7,.p95_us=6123};
LiveWindow metrics_window(void) {return reported;}
static bool navigate(const char *action)
{
    request=action;accepted=false;snapshot.ms+=60;press(0);assert(!request);return accepted;
}
static void live_flows(void)
{
    IpNetwork net=mock_net;
    CONFIGURATION old=c;
    SERVER_DATA previous=s;
    bool ru=ui_prefs.ru;
    menu_close();state=STATE_CONNECTED;
    c=(CONFIGURATION){.app="Desktop",.address="192.168.1.25",.host_count=1};
    strcpy(c.hosts[0],c.address);
    s=(SERVER_DATA){.uuid="secret",.paired=true};
    mock_net=(IpNetwork){0};KEY(DOWN);tap(1005,42);assert(page==LIVE_VIEW);
    KEY(X);assert(live_failed && !live_active());
    mock_net=(IpNetwork){.local={192,168,1,25},.mask={255,255,255,0}};
    KEY(X);assert(live_active() && !live_control() && private_frames>0);KEY(B); KEY(B);
    assert(!navigate("lab") && page==HOME && strstr(reply,"\"screen\":\"home\""));
    ui_prefs.ru=true;
    KEY(DOWN); KEY(ZR); KEY(Y); assert(!live_active());
    KEY(RIGHT);shot("39-live-ru");KEY(X);assert(live_control());KEY(B);KEY(B);
    assert(navigate("lab") && page==LAB);
    assert(navigate("right") && draft.latest_frame && !c.latest_frame);
    assert(strstr(reply,"\"key\":\"latest_frame\"") && strstr(reply,"\"value\":0"));
    assert(navigate("down") && strstr(reply,"\"value\":1"));
    assert(!navigate("save") && !navigate("a") && !navigate("+"));
    assert(strstr(reply,"\"note\":1"));
    assert(navigate("y") && lab_confirm && navigate("x") && !draft.latest_frame);
    assert(navigate("b") && page==HOME);
    assert(navigate("settings") && !navigate("y") && navigate("b"));
    assert(navigate("doctor") && !navigate("x") && navigate("down"));
    assert(navigate("b") && page==HELP && navigate("b"));
    assert(navigate("report") && navigate("b") && page==HOME);
    assert(navigate("games") && !navigate("y") && !navigate("a") && navigate("b"));
    assert(navigate("lab"));
    request="right";snapshot.ms+=60;KEY(DOWN);
    assert(!accepted && lab==1 && !navigate("right"));KEY(B);
    assert(page==HOME && s.paired && !strcmp(s.uuid,"secret") && !c.latest_frame);
    state=STATE_STREAMING;snapshot.ms+=60;request="lab";menu_live_stream(&c);
    assert(!accepted && strstr(reply,"\"screen\":\"stream\"") && strstr(reply,"\"p95_us\":6123"));
    state=STATE_CONNECTED;KEY(DOWN);KEY(ZR);snapshot.ms+=LIVE_SESSION_MS;press(0);
    assert(!live_active() && page==LIVE_VIEW);
    KEY(X);assert(live_active() && !live_control());
    menu_live_shutdown();assert(!live_active() && !worker_started);
    KEY(RIGHT);KEY(RIGHT);KEY(Y);KEY(X);assert(live_confirm && !live_active());
    shot("39-qa-ru");KEY(B);assert(!live_confirm && !live_active());KEY(X);KEY(A);
    assert(live_active() && live_qa() && live_push_allowed());press(0);
    KEY(B);KEY(B);
    assert(!navigate("native"));
    assert(navigate("probe") && qa.sd==1);
    assert(navigate("lab") && navigate("right") && navigate("apply"));
    assert(qa.plan.latest_frame && !c.latest_frame);
    assert(navigate("restore") && !qa.plan.latest_frame);
    assert(navigate("response") && qa.plan.stream.bitrate==3500 && !c.stream.bitrate);
    CONFIGURATION original=c;
    assert(navigate("start") && state==STATE_CONNECTING && c.stream.bitrate==3500);
    assert(menu_tune_host(&s) && menu_qa_running());
    state=STATE_STREAMING;
    snapshot.ms+=60;request="measure";menu_live_stream(&c);assert(accepted && !under_pressure);
    snapshot.ms+=60;request="padlab";menu_live_stream(&c);assert(!accepted);
    qa.allow_taps=true;
    snapshot.ms+=60;request="padlab";menu_live_stream(&c);assert(accepted);
    snapshot.ms+=60;request="tap";menu_live_stream(&c);assert(accepted);
    snapshot.ms+=60;request="tap";menu_live_stream(&c);assert(!accepted);
    snapshot.ms+=60;request="native";menu_live_stream(&c);assert(accepted);
    snapshot.ms+=60;request="lim709";menu_live_stream(&c);assert(accepted);
    snapshot.ms+=60;request="normal";menu_live_stream(&c);assert(accepted);
    ++reported.window;reported.p95_us=16000;
    for(int i=0;i<2;++i) {
        snapshot.ms+=60;menu_live_stream(&c);
        assert(under_pressure && pressure_windows==1 && max_pressure_p95==16000);
    }
    ++reported.window;reported.p95_us=6123;
    snapshot.ms+=60;menu_live_stream(&c);
    assert(!under_pressure && strstr(reply,"\"pressure_windows\":1"));
    snapshot.ms+=60;request="stop";menu_live_stream(&c);assert(accepted && state==STATE_STOP_STREAM);
    have_report=true;
    mock_trial=(TrialResult){.duration_us=TRIAL_US,.frames=3599,.p99_us=19000,.p95_us=17100,.worst_us=22200,
        .fps=60,.have_display_queue=true,.have_audio_queue=true,.audio_blocks=100};
    menu_tune_return(&c,false);assert(live_qa() && !memcmp(&c,&original,sizeof c));
    assert(navigate("results") && strstr(reply,"\"run\":1") && strstr(reply,"\"pass\":1"));
    assert(navigate("quality") && navigate("start"));
    state=STATE_STREAMING; snapshot.ms+=LIVE_SESSION_MS;menu_live_stream(&c);
    assert(!live_active() && !worker_started && state==STATE_STOP_STREAM);
    menu_tune_return(&c,false);assert(!memcmp(&c,&original,sizeof c) && !menu_qa_running());
    have_report=false;mock_trial=(TrialResult){0};progress=TRIAL_OFF;
    // A failed GX2 lock after a private view must never reuse the old frame.
    fail_lock=true; Font_BeginCanvas(); Font_EndCanvas(); fail_lock=false;
    int before=draws;Font_Draw();assert(draws==before);
    s=previous;c=old;mock_net=net;ui_prefs.ru=ru;state=STATE_DISCONNECTED;menu_close();
}
