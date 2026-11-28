#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "mbio/mb_define.h"
#include "mbio/mb_process.h"
#include "mbio/mb_status.h"
extern "C" int mb_esf_apply_indexed(int, struct mb_esf_struct *, double, int, int, char *, int *);

struct Result {
  double ms;
  std::vector<char> flags;
  std::vector<mb_edit_struct> edits;
  int cursor;
};
using Apply = decltype(&mb_esf_apply);
static Result run(Apply apply, const std::vector<mb_edit_struct>& input,
                  int beams, int pings, int mode) {
  Result r{};
  r.edits = input;
  r.flags.resize(static_cast<size_t>(beams)*pings, MB_FLAG_NONE);
  mb_esf_struct esf{};
  esf.version=3; esf.mode=mode; esf.nedit=r.edits.size(); esf.edit=r.edits.data();
  int error=MB_ERROR_NO_ERROR;
  auto start=std::chrono::steady_clock::now();
  for(int p=0;p<pings;p++){
    if(apply(0,&esf,1600000000.0+p*0.25,0,beams,
             r.flags.data()+static_cast<size_t>(p)*beams,&error)!=MB_SUCCESS)
      std::abort();
  }
  r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  r.cursor=esf.startnextsearch;
  return r;
}
int main(){
  constexpr int pings=2048;
  for(int beams : {128,512,1024}){
    for(int density : {1,8,64,256}){
      if(density>beams)continue;
      std::vector<mb_edit_struct> events;
      for(int p=0;p<pings;p++){
        for(int j=0;j<density;j++){
          int b=(p*13+j*17)%beams;
          events.push_back({1600000000.0+p*0.25,b,MBP_EDIT_FILTER,0});
          if(j%11==0)events.push_back({1600000000.0+p*0.25,b,MBP_EDIT_UNFLAG,0});
        }
      }
      for(int mode : {MB_ESF_MODE_EXPLICIT,MB_ESF_MODE_IMPLICIT_NULL,MB_ESF_MODE_IMPLICIT_GOOD}){
        std::vector<double> oldtimes,newtimes;
        for(int repeat=0;repeat<3;repeat++){
          auto a=run(mb_esf_apply,events,beams,pings,mode);
          auto b=run(mb_esf_apply_indexed,events,beams,pings,mode);
          if(a.flags!=b.flags || a.cursor!=b.cursor || a.edits.size()!=b.edits.size())
            return 1;
          for(size_t i=0;i<a.edits.size();i++)if(a.edits[i].use!=b.edits[i].use)return 2;
          oldtimes.push_back(a.ms);newtimes.push_back(b.ms);
        }
        std::sort(oldtimes.begin(),oldtimes.end());std::sort(newtimes.begin(),newtimes.end());
        std::printf("ESF beams=%d edits_per_ping=%d mode=%d old_ms=%.3f indexed_ms=%.3f speedup=%.3f parity=PASS\n",
                    beams,density,mode,oldtimes[1],newtimes[1],oldtimes[1]/newtimes[1]);
      }
    }
  }
}
