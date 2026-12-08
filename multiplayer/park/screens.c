// Pictures of the menus without playing: ./screens.sh, then look at build/screens/sheet.png. Includes core.c, so it can set any screen up.
#include "core.c"
static const uint8_t *px; static size_t pit;
static bool e_(unsigned c, void *d){(void)c;(void)d;return true;}
static void v_(const void *d,unsigned w,unsigned h,size_t p){(void)w;(void)h;px=d;pit=p;}
static size_t a_(const int16_t*d,size_t n){(void)d;return n;}
static void p_(void){} static int16_t i_(unsigned a,unsigned b,unsigned c,unsigned d){(void)a;(void)b;(void)c;(void)d;return 0;}
static void shot(const char*dir,const char*n){char f[300];snprintf(f,300,"%s/%s.ppm",dir,n);retro_run();FILE*o=fopen(f,"wb");fprintf(o,"P6 640 480 255\n");
 for(int y=0;y<480;y++)for(int x=0;x<640;x++){uint16_t c=((const uint16_t*)(px+y*pit))[x];fputc((c>>11)<<3,o);fputc((c>>5&63)<<2,o);fputc((c&31)<<3,o);}fclose(o);}
int main(int c,char**v){(void)c;retro_set_environment(e_);retro_set_video_refresh(v_);retro_set_audio_sample_batch(a_);retro_set_input_poll(p_);retro_set_input_state(i_);
 retro_load_game(NULL);for(int i=0;i<40;i++)retro_run();shot(v[1],"1title");go(MENU);shot(v[1],"2menu");go(HOW);cursor=2;shot(v[1],"3how");
 go(ROOMS);since=2;shot(v[1],"4rooms-empty");since=2;room_count=3;rooms[0]=(struct Listed){"XPark-A2-11",2,PARTY,0,0,0};rooms[1]=(struct Listed){"",7,4,3,10,5};rooms[2]=(struct Listed){"",1,0,2,2,6};cursor=1;shot(v[1],"5rooms");
 go(CODE);strcpy(code,"KWMZ");cursor=2;shot(v[1],"6code");say("No room has that code.\nAsk the host for it again.");shot(v[1],"7msg");
 mode=FAR;hosting=1;go(LINKING);stage=9;shot(v[1],"8linking");return 0;}
