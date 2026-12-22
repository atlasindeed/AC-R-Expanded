/* Process-only checks run before settings, save selection and UI startup.
 * Use a new scratch path in the test working directory. Never resolve
 * ACR_SAVE or use a remembered slot, and suppress the arena sidecar. */
#define SAVE_CHECK(expr) do { if (!(expr)) { SDL_Log("save check failed at %d: %s",__LINE__,#expr); return 1; } } while (0)

static int save_fixture(const char *unused, int rate, acr_gen1_arena *ladder,
                        acr_gen1_arena_world *world) {
    (void)unused;
    (void)rate;
    static acr_gen1_rogue_foe roster[49];
    for (int i=0;i<49;++i) {
        roster[i].arena=ACR_GEN1_ARENA_MOA;
        roster[i].entries=50;
        roster[i].rank=i+1;
    }
    world->foe=roster;
    world->foes=49;
    acr_gen1_arena_new(ladder,world);
    SAVE_CHECK(acr_gen1_arena_story_rank(ladder,14));
    const uint8_t parts[ACR_GEN1_SLOT_COUNT]={0};
    acr_gen1_hangar_new(&g_hangar,parts,0,12345);
    missions_record()->moa.chapter=14;
    for (int i=0;i<ACR_GEN1_BUILD_MAX;++i)
        SAVE_CHECK(acr_gen1_builds_add(&g_builds,&g_hangar,0,i+1)==i);
    const char *path=g_cur_save[0];
    SAVE_CHECK(hangar_save());
    size_t size=0;
    char *data=SDL_LoadFile(path,&size);
    SAVE_CHECK(data);
    char *mark=SDL_strstr(data,ARENA_MARK);
    SAVE_CHECK(mark);
    /* A corrupt embedded ladder must not import the garage alone. */
    SAVE_CHECK(SDL_SaveFile(path,data,(size_t)(mark-data)+sizeof ARENA_MARK-1));
    g_hangar.credits=777;
    missions_record()->moa.chapter=3;
    g_builds.count=0;
    g_unsaved=1;
    int rejected=!hangar_load() && g_hangar.credits==777 && missions_record()->moa.chapter==3 &&
                 !g_builds.count && g_unsaved;
    SDL_Log("Rejected damaged ladder without changing session: %d",rejected);
    SAVE_CHECK(SDL_SaveFile(path,data,size));
    SDL_free(data);
    SAVE_CHECK(hangar_load() && g_hangar.credits==12345 && g_builds.count==ACR_GEN1_BUILD_MAX);
    /* Fill shop stock until the garage and builds fit inside the old
     * 64 KiB buffer but the combined file no longer does. */
    size_t required=0;
    for (int i=0;i<ACR_GEN1_CAT_COUNT*ACR_GEN1_PART_MAX;++i) {
        g_hangar.stock[i/ACR_GEN1_PART_MAX][i%ACR_GEN1_PART_MAX]=255;
        required=acr_gen1_save_write(&g_hangar,NULL,0)+acr_gen1_mission_record_write(missions_record(),NULL,0)
                +acr_gen1_builds_write(&g_builds,NULL,0);
        if (required>=65000) break;
    }
    SAVE_CHECK(hangar_save());
    data=SDL_LoadFile(path,&size);
    SAVE_CHECK(data);
    SDL_Log("Large save: body %zu bytes, file %zu bytes, ladder present %d",required,size,
            SDL_strstr(data,ARENA_MARK)!=NULL);
    SDL_free(data);
    SDL_zero(*ladder);
    SAVE_CHECK(hangar_load() && arena_moa_rank()==15 && g_builds.count==ACR_GEN1_BUILD_MAX);
    SAVE_CHECK(rejected);
    return 0;
}

/* Only called inside arena_check_campaign with a private scratch slot. */
static int campaign_checkpoint(acr_gen1_hangar *h, acr_gen1_arena *ladder) {
    static char record[65536], arena[32768], restored[65536];
    size_t m=acr_gen1_mission_record_write(missions_record(),record,sizeof record);
    size_t a=arena_write_text(arena,sizeof arena);
    SAVE_CHECK(m && m<sizeof record && a && a<sizeof arena);
    g_hangar=*h;
    SDL_zero(g_builds);
    SAVE_CHECK(acr_gen1_builds_add(&g_builds,h,0,1)==0);
    g_settings.autosave=1;
    SAVE_CHECK(hangar_autosave() && !g_unsaved);
    SDL_zero(g_hangar);
    SDL_zero(g_builds);
    SDL_zero(*ladder);
    SDL_zero(*missions_record());
    g_settings.autosave=0;
    SAVE_CHECK(!hangar_autosave() && g_unsaved);
    SAVE_CHECK(hangar_load() && !g_unsaved && g_builds.count==1);
    SAVE_CHECK(g_hangar.credits==h->credits && !memcmp(g_hangar.fitted,h->fitted,sizeof h->fitted));
    SAVE_CHECK(acr_gen1_mission_record_write(missions_record(),restored,sizeof restored)==m);
    SAVE_CHECK(!memcmp(record,restored,m));
    SAVE_CHECK(arena_write_text(restored,sizeof restored)==a && !memcmp(arena,restored,a));
    *h=g_hangar;
    SDL_Log("Disk reload chapter %d, finished %d, rank %d, credits %d",
            missions_record()->moa.chapter,missions_record()->moa.finished,arena_moa_rank(),h->credits);
    return 0;
}

static int desktop_save_check(const char *root, int chase) {
    SDL_PathInfo info;
    char *path=g_cur_save[0];
    SDL_snprintf(path,sizeof g_cur_save[0],"acr-check-%llu.acrsave",(unsigned long long)SDL_GetPerformanceCounter());
    if (SDL_GetPathInfo(path,&info)) return 1;
    int result=root ? missions_disk_check(root,campaign_checkpoint,chase) : arena_check_campaign(NULL,0,save_fixture);
    if (SDL_GetPathInfo(path,&info) && !SDL_RemovePath(path)) return 1;
    return result;
}
#undef SAVE_CHECK
