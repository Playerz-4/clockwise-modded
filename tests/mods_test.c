/* Mods: the examples, every command on every pet in random states, and mods that try to hang, crash or get out. Is meant for
 * the sanitizers: cc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift,alignment -DCW_AI -DCW_MODS -DCW_CURSOR_GRAB -Isrc tests/mods_test.c
 *   src/frames_data.c src/art_blobs.c src/puff.c src/lua_all.c -lm -o /tmp/mt && /tmp/mt FOLDER SEED SECONDS   (FOLDER: empty, its own) */
static char g_dir[400];
#define STRESS_MAIN ai_stress_main
#include "ai_stress.c"
static void press_seen(void) { }
static int bad;
static void put(const char *name, const char *text) { char p[640], n[80]; snprintf(n, sizeof n, "%s.lua", name); mod_root(p, sizeof p, n); if (text) mod_write(p, text, strlen(text)); else remove(p); mods_scan(); }
static Mod *get(const char *id) { for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].id, id)) return &g_mod[i]; return NULL; }
static void run(double s) { for (int f = 0; f < s / FRAME_DT; f++) frame(); }
#define OK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static void ready(int who) { for (int i = 0; i < 6000 && !uq_free(&g_pets[who]); i++) { if (!g_pets[who].alive) spawn(who, NULL); frame(); } }
static void hostile(const char *code, const char *want)            /* has to end quickly and with this message */
{
    Mod *m = NULL; if (strstr(code, "trey")) ready(WHO_TREY); clock_t t = clock(); if (getenv("V")) printf("%.70s\n", code); put("evil", code); run(0.2); m = get("evil"); double s = (double)(clock() - t) / CLOCKS_PER_SEC;
    if (getenv("V")) printf("   %.2f s\n", s); if (!m || (want ? !strstr(m->err, want) : m->err[0] != 0) || s > 8) { printf("FAIL: %.90s\n   -> \"%s\" after %.2f s, wanted \"%s\"\n", code, m ? m->err : "?", s, want ? want : ""); bad++; }
    put("evil", NULL); frame(); if (m && m->L) { printf("FAIL: still there\n"); bad++; }
}
int main(int c, char **v)
{
    setvbuf(stdout, NULL, _IOLBF, 0); snprintf(g_dir, sizeof g_dir, "%s", c > 1 ? v[1] : "/tmp/cw-mods"); int seed = c > 2 ? atoi(v[2]) : 1, secs = c > 3 ? atoi(v[3]) : 20; char *u;
    srand(seed); work_r = SW; work_b = WORK_B; nwins = 0; core_init(); g_size = SIZE_MEDIUM; bl_init(&g_blood, SW, WORK_B, 1.0f); refresh_plats(); g_cx = 5; g_cy = 5; ai_load();
    spawn(WHO_TREY, NULL); spawn(WHO_KAI, NULL); spawn(WHO_BREAD, NULL); run(6);
    OK(g_mod_ready); OK(g_nmod == 0);
    /* the settings window's side */
    for (int i = 0; i < MOD_EXAMPLES; i++) { char q[20]; snprintf(q, sizeof q, "modex %d", i); u = cw_ui_call(q); OK(js_get(js_root(u), "mods") != NULL); free(u); }
    run(1); for (int i = 0; i < g_nmod; i++) { if (g_mod[i].err[0]) printf("%s: %s\n", g_mod[i].id, g_mod[i].err); OK(g_mod[i].L && !g_mod[i].err[0]); }
    OK(g_nmod == MOD_EXAMPLES && mod_menus() == 3);
    u = cw_ui_call("modset\njuggler\nballs\n6"); OK(strstr(u, "\"value\":6")); free(u);
    u = cw_ui_call("modtog\nparty"); OK(!get("party")->L && mod_menus() == 2); free(u); free(cw_ui_call("modtog\nparty")); OK(get("party")->L && mod_menus() == 3);
    OK(mod_talk(WHO_TREY, "hello, my name is Bob")); OK(!mod_talk(WHO_TREY, "what do you think about bread"));
    free(cw_ui_call("modreload")); u = NULL; OK(mod_talk(WHO_TREY, "who am i")); 
    { int on, cmd; for (int i = 0; i < mod_menus(); i++) { mod_menu_line(i, &cmd, &on); handle_cmd(&g_pets[WHO_KAI], cmd); run(2); } } run(8);
    for (int i = 0; i < g_nmod; i++) { if (g_mod[i].err[0]) printf("%s: %s\n", g_mod[i].id, g_mod[i].err); OK(!g_mod[i].err[0]); }
    ready(WHO_BREAD); mod_tool(WHO_BREAD, "juggle", ""); run(0.2); OK(g_pets[WHO_BREAD].uq == UQ_MOD); free(cw_ui_call("moddel\njuggler")); OK(g_pets[WHO_BREAD].uq != UQ_MOD); run(1);
    /* what the README promises */
    put("t1", "local p=cw.pet('trey') assert(p==cw.pet('Trey') and p.name=='Trey' and p.out) assert(cw.pet('nobody at all')==nil)"
              "assert(io==nil and os==nil and debug==nil and package==nil and dofile==nil and string.dump==nil)"
              "local s=cw.screen() assert(s.width>100 and #cw.pets()==3 and #cw.everyone()>30) assert(cw.clock().year>2024)"
              "cw.store.a={1,2,{b='x\\ny\"'}} cw.save() p.mine=5 assert(p.mine==5) assert(not pcall(function() p.y=3 end)) assert(not pcall(function() p.x=3 end))"
              "assert(not pcall(cw.on,'nonsense',print)) local n=0 cw.every(0.1,function() n=n+1 end) cw.after(1,function() assert(n>5 and n<15) cw.store.timer=true end)"
              "cw.run(function() cw.wait(0.5) cw.store.film=true end) p:wear('crown') assert(p:wearing('Crown')) p:take_off('Crown') assert(not p:wearing('Crown'))"
              "assert(not pcall(p.wear,p,'nothing')) cw.log('hi',1,nil) cw.on('spawn',function(q) cw.store.spawned=q.name end) cw.on('leave',function(q) cw.store.left=q.name end)"
              "cw.on('click',function(q) cw.store.click=q.name end) p:walk_to(s.left+300) cw.after(9,function() cw.store.x=p.x end)");
    run(2); poke(&g_pets[WHO_KAI]); spawn(WHO_MINA, NULL); run(3); begin_bye(&g_pets[WHO_MINA]); run(6);
    { Mod *m = get("t1"); if (m->err[0]) printf("t1: %s\n", m->err); OK(!m->err[0]);
      put("t1", "local s=cw.store assert(s.a[3].b=='x\\ny\"' and s.timer and s.film and s.spawned=='Mina' and s.left=='Mina' and s.click=='Kai')"); if (get("t1")->err[0]) printf("t1: %s\n", get("t1")->err); OK(!get("t1")->err[0]); }
    put("t1", "local i=0 cw.on('say',function(p,t) i=i+1 if t=='abc' then return 'changed' end if t=='quiet' then return false end end) cw.after(0.1,function() assert(i>=2) end)");
    { wchar_t b[300]; OK(!wcscmp(mod_say(&g_pets[0], L"abc", b, 300), L"changed")); OK(!mod_say(&g_pets[0], L"quiet", b, 300)); OK(!wcscmp(mod_say(&g_pets[0], L"other", b, 300), L"other")); } run(0.5); OK(!get("t1")->err[0]); put("t1", NULL);
    /* mods that misbehave */
    hostile("while true do end", "took too long");
    hostile("while true do pcall(function() while true do end end) end", "took too long");
    hostile("while true do coroutine.resume(coroutine.create(function() while true do end end)) end", "took too long");
    hostile("local function f() xpcall(function() while true do end end, function() while true do end end) end while true do f() end", "took too long");
    hostile("cw.run(function() while true do end end)", "took too long");
    hostile("table.move({},1,math.maxinteger-2,2)", "took too long");
    hostile("table.insert(setmetatable({},{__len=function() return 1<<60 end}),1,1)", "took too long");
    hostile("table.sort(setmetatable({},{__len=function() return (1<<31)-2 end,__index=function() return 1 end}))", "");
    hostile("string.rep('',1<<60)", "took too long");
    hostile("string.find(('a'):rep(5000),('.-'):rep(20)..'b')", "took too long");
    hostile("string.find(('a'):rep(8000000),('a'):rep(4000000)..'b',1,true) while true do end", "took too long");
    hostile("local t={} while true do t[#t+1]=('x'):rep(100000)..#t end", "not enough memory");
    hostile("local s='x' while true do s=s..s end", "not enough memory");
    hostile("setmetatable({},{__gc=function() end})", "__gc");
    hostile("load('\\27Lua')()", ""); hostile("assert(load('\\27Lua'))", "binary");
    hostile("local function f() return f() + 1 end f()", "");
    /* every piece of code in the README */
    char *rd = calloc(1, sizeof MOD_README + 1); memcpy(rd, MOD_README, sizeof MOD_README); int blocks = 0;
    for (char *q = rd; (q = strstr(q, "```lua\n")) != NULL; blocks++) {
        char *e = strstr(q += 7, "```"); static char code[9000];
        snprintf(code, sizeof code, "local p = cw.pet('Trey') %.*s", (int)(e - q), q); put("readme", code); for (int i = 0; i < 80; i++) frame();
        if (!get("readme") || get("readme")->err[0]) { printf("FAIL: README block %d: %s\n", blocks, get("readme") ? get("readme")->err : "not there"); bad++; }
        put("readme", NULL); frame();
    }
    free(rd); OK(blocks >= 7);
    { put("readme", "local p=cw.pet('trey') cw.log('HIGH', p.height/p.size)"); for (int i = 0; i < 80; i++) frame(); put("readme", NULL); }
    hostile("this is not lua", "syntax error");
    hostile("cw.on('tick', function() error('oops') end)", "oops");
    hostile("cw.on('say', function(p) p:say('again') end) cw.pets()[1]:say('one')", NULL);
    hostile("string.gsub=nil string.format=nil table.concat=nil ipairs=nil pairs=nil type=nil cw.log=nil", NULL);
    hostile("cw.mod{name='\"}]<script>\\1\\255'} cw.option{id='\"',default='\\\\'} cw.option{id='n',default=0/0,min=-1/0,max=1/0}", NULL);
    hostile("local t={} t.t=t cw.store.t=t cw.save()", "too deep");
    hostile("cw.pet('trey'):act{seconds=1e9,draw=function(g) for i=1,1e9 do g.disc(0,0,200,'red') end end}", "took too long");
    hostile("cw.pet('trey'):act{draw=function(g) g.disc(0/0,1/0,-1/0,'red') g.text(0,0,('x'):rep(9999),1e9) g.sprite(cw.sprite('a',{a=1}),1e300,0,1e300) end}", NULL);
    hostile("for i=1,1e4 do cw.every(0.03,function() end) end", NULL); hostile("for i=1,100 do cw.menu('x',print) end", "too many menu lines");
    hostile("cw.gravity(-5) cw.speed(0) cw.bounce(1e9)", NULL); OK(g_tscale > 0 && g_gscale >= 0);
    u = NULL;
    /* everything on everybody, at random */
    put("t2", "local all={} for k in ('wave follow jump sit hang edge climb_up climb_down boost ceiling underside shake pull stretch group trick unique dance ragdoll shoot revive patch undress sleep wake stand bye chatter evil poke stop'):gmatch('%S+') do all[#all+1]=k end "
              "local two={'talk','hug','tag','greet','laser','walk_to'} local pose={'stand','walk','run','conga','sit','sleep','wave','fall','leap','clap','cheer','point','dab','bop','think','sip'} local r=math.random "
              "local function any(p) local k=r(12) local s=cw.screen() if k<=4 then p[all[r(#all)]](p) elseif k==5 then p:throw(r(-3000,3000),r(-3000,3000)) elseif k==6 then p:teleport(r(-500,3000),r(-500,3000)) elseif k==7 then p:leap(r(0,2000),r(0,1500)) "
              "elseif k==8 then local o=cw.random_pet() if o and o~=p then p[two[r(#two)]](p,o) end elseif k==9 then p:walk_to(r(-100,2500),r(2)==1) elseif k==10 then local o=cw.random_pet() if o then p:chat(o,{'a','b','c'}) end "
              "else local q=pose[r(#pose)] p:act{seconds=r(4),say='x',step=function(p,t) p.lift=r(80) p.angle=r(360) p.x=p.x+r(-9,9) p.hidden=r(9)==1 p.facing=r(2)*2-3 if r(60)==1 then any(cw.random_pet() or p) end return q,t*5 end,"
              "draw=function(g,t) g.line(g.hand_x,g.hand_y,r(-300,300),r(-50,400),'red',r(9)) g.sprite(cw.sprite('ab\\nba',{a='red',b='#00ff00'}),r(-90,90),r(200),3) g.text(0,150,'HI 42') g.box(r(90),r(90),r(90),r(90),1) end,done=function(p) if r(3)==1 then any(p) end end} end end "
              "cw.on('tick',function() local p=cw.random_pet() if p and r(4)==1 then any(p) end if #cw.pets()<5 or r(200)==1 then local l=cw.everyone() cw.spawn(l[r(#l)].name) end if r(300)==1 then cw.gravity(r(0,3)) end end) "
              "for _,e in ipairs{'state','land','die','grab','leave','window','thrown'} do cw.on(e,function(p) if r(20)==1 then any(p) end end) end cw.on('say',function(p,t) if r(30)==1 then any(p) end if r(5)==1 then return t:upper() end end)");
    if (get("t2")->err[0]) { printf("t2: %s\n", get("t2")->err); bad++; }
    time_t end = time(NULL) + secs; int n = 0;
    while (time(NULL) < end) { for (int i = 0; i < 200; i++) frame(); n += 200; int k = rnd(0, 400);
        if (k < 5) { char o[2000]; snprintf(o, sizeof o, "-- %d", n); free(cw_ui_call("modtog\nt2")); free(cw_ui_call("modtog\nt2")); }
        else if (k < 20) uq_begin(&g_pets[WHO_TREY], UQ_YOYO), g_pets[WHO_TREY].alive ? 0 : (g_pets[WHO_TREY].uq = 0);
        else if (k < 40) { for (int i = 0; i < WHO_COUNT; i++) if (g_pets[i].alive && rnd(0, 1)) { despawn(&g_pets[i]); } }
        if (get("t2")->err[0]) { printf("t2: %s\n", get("t2")->err); bad++; break; } }
    for (int i = 0; i < g_nmod; i++) mod_close(&g_mod[i]);
    printf("%d frames, %d bad\n", n, bad); return bad != 0;
}
