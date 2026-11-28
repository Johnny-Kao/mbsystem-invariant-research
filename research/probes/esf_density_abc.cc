#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "mbio/mb_define.h"
#include "mbio/mb_process.h"
#include "mbio/mb_status.h"
extern "C" int mb_esf_apply_indexed(int, struct mb_esf_struct *, double, int, int, char *, int *);
extern "C" int mb_esf_apply_hybrid(int, struct mb_esf_struct *, double, int, int, char *, int *);

struct Result {
  double ms;
  std::vector<char> flags;
  std::vector<mb_edit_struct> edits;
  int cursor;
  int error;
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
  r.error=error;
  return r;
}
static bool equal(const Result& a,const Result& b) {
  if(a.flags!=b.flags || a.cursor!=b.cursor || a.error!=b.error || a.edits.size()!=b.edits.size())return false;
  for(size_t i=0;i<a.edits.size();i++){
    const auto& x=a.edits[i];const auto& y=b.edits[i];
    if(x.use!=y.use || x.action!=y.action || x.beam!=y.beam || x.time_d!=y.time_d)return false;
  }
  return true;
}
static double median(std::vector<double> x){
  std::sort(x.begin(),x.end());return (x[2]+x[3])*0.5;
}
int main(){
  constexpr int pings=4096;
  const std::array<Apply,3> funcs{mb_esf_apply,mb_esf_apply_indexed,mb_esf_apply_hybrid};
  // Every variant runs first, second and third equally often.
  const int orders[6][3]={{0,1,2},{1,2,0},{2,0,1},{2,1,0},{1,0,2},{0,2,1}};
  for(int beams : {128,512,1024}){
    for(int density : {0,1,2,4,7,8,16,64,256}){
      if(density>beams)continue;
      std::vector<mb_edit_struct> events;
      for(int p=0;p<pings;p++){
        for(int j=0;j<density;j++){
          // Exactly density events per ping, including repeated edits.
          bool duplicate=j>0 && j%11==0;
          int b=(p*13+(duplicate?j-1:j)*17)%beams;
          events.push_back({1600000000.0+p*0.25,b,duplicate?MBP_EDIT_UNFLAG:MBP_EDIT_FILTER,0});
        }
      }
      for(int mode : {MB_ESF_MODE_EXPLICIT,MB_ESF_MODE_IMPLICIT_NULL,MB_ESF_MODE_IMPLICIT_GOOD}){
        std::array<std::vector<double>,3> times;
        for(auto f:funcs)run(f,events,beams,pings,mode); // warmup
        for(auto& order:orders){
          std::array<Result,3> out;
          for(int k:order)out[k]=run(funcs[k],events,beams,pings,mode);
          if(!equal(out[0],out[1]) || !equal(out[0],out[2])){
            std::fprintf(stderr,"PARITY_FAIL beams=%d events=%d mode=%d\n",beams,density,mode);
            return 1;
          }
          for(int k=0;k<3;k++)times[k].push_back(out[k].ms);
        }
        double a=median(times[0]),b=median(times[1]),c=median(times[2]);
        auto range=[](const std::vector<double>& t){return *std::max_element(t.begin(),t.end())-*std::min_element(t.begin(),t.end());};
        std::printf("ABC beams=%d events=%d mode=%d A_ms=%.6f B_ms=%.6f C_ms=%.6f B_speedup=%.3f C_speedup=%.3f A_range_ms=%.6f B_range_ms=%.6f C_range_ms=%.6f parity=PASS\n",
                    beams,density,mode,a,b,c,a/b,a/c,range(times[0]),range(times[1]),range(times[2]));
        std::fflush(stdout);
      }
    }
  }
}
