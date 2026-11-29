#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "mbio/mb_define.h"
#include "mbio/mb_process.h"
#include "mbio/mb_status.h"

extern "C" int mb_esf_apply_clone(int, struct mb_esf_struct *, double, int, int, char *, int *);
extern "C" int mb_esf_apply_candidate(int, struct mb_esf_struct *, double, int, int, char *, int *);
using Apply = decltype(&mb_esf_apply);
constexpr double epoch = 1600000000.0;
constexpr std::array<Apply,3> variants{mb_esf_apply,mb_esf_apply_clone,mb_esf_apply_candidate};

struct Result {
  double ms=0;
  std::vector<char> flags, stream;
  std::vector<mb_edit_struct> edits;
  int cursor=0,error=0;
};
struct Ping { double t; int head; };

static Result run(Apply apply,const std::vector<mb_edit_struct>& edits,
                  const std::vector<char>& flags,const std::vector<Ping>& pings,
                  int beams,int mode,int version,bool save) {
  Result r;
  r.edits=edits; r.flags=flags;
  mb_esf_struct esf{};
  esf.version=version; esf.mode=mode; esf.nedit=r.edits.size(); esf.edit=r.edits.data();
  if(save){
    esf.essfp=std::tmpfile();
    if(!esf.essfp)std::abort();
  }
  int error=MB_ERROR_NO_ERROR;
  auto start=std::chrono::steady_clock::now();
  for(size_t p=0;p<pings.size();p++){
    if(apply(0,&esf,pings[p].t,pings[p].head,beams,r.flags.data()+p*beams,&error)!=MB_SUCCESS)
      std::abort();
  }
  r.ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
  r.cursor=esf.startnextsearch;r.error=error;
  if(save){
    if(std::fflush(esf.essfp)!=0)std::abort();
    std::rewind(esf.essfp);
    char buf[4096];size_t n;
    while((n=std::fread(buf,1,sizeof(buf),esf.essfp))>0)r.stream.insert(r.stream.end(),buf,buf+n);
    if(std::ferror(esf.essfp))std::abort();
    std::fclose(esf.essfp);
  }
  return r;
}
static bool equal(const Result& a,const Result& b) {
  if(a.flags!=b.flags || a.stream!=b.stream || a.cursor!=b.cursor || a.error!=b.error || a.edits.size()!=b.edits.size())return false;
  for(size_t i=0;i<a.edits.size();i++){
    const auto& x=a.edits[i];const auto& y=b.edits[i];
    if(x.use!=y.use || x.action!=y.action || x.beam!=y.beam || x.time_d!=y.time_d)return false;
  }
  return true;
}
static double median(std::vector<double> x){
  std::sort(x.begin(),x.end());return (x[2]+x[3])*0.5;
}
static void compare(const Result& a,const Result& b,const char* label){
  if(!equal(a,b)){std::fprintf(stderr,"PARITY_FAIL %s\n",label);std::exit(1);}
}
int main(){
  const int modes[]={MB_ESF_MODE_EXPLICIT,MB_ESF_MODE_IMPLICIT_NULL,MB_ESF_MODE_IMPLICIT_GOOD};
  int cases=0, nonempty_streams=0;
  for(int version:{1,2,3}) for(int mode:modes) for(int density:{0,1,7,8,16,64}){
    constexpr int beams=32;
    std::vector<Ping> pings;
    std::vector<mb_edit_struct> edits;
    const int actions[]={MBP_EDIT_FLAG,MBP_EDIT_FILTER,MBP_EDIT_SONAR,MBP_EDIT_UNFLAG,MBP_EDIT_ZERO};
    for(int t=0;t<20;t++)for(int head:{0,1}){
      double time=epoch+t*.25;
      pings.push_back({time,head});
      int offset=head*MB_ESF_MULTIPLICITY_FACTOR;
      for(int j=0;j<density;j++){
        // Duplicate edits, out-of-range beam numbers, all actions, previously used edits.
        int beam=(j*7+t)%beams;
        if(j%13==12)beam=beams+1;
        edits.push_back({time,offset+beam,actions[j%5],j%9==8?100:0});
      }
    }
    std::vector<char> flags(pings.size()*beams,MB_FLAG_NONE);
    for(size_t i=0;i<flags.size();i++){
      if(i%13==0)flags[i]=MB_FLAG_NULL;
      else if(i%11==0)flags[i]=MB_FLAG_FLAG|MB_FLAG_MANUAL;
      else if(i%17==0)flags[i]=MB_FLAG_FLAG|MB_FLAG_INTERPOLATE;
    }
    auto a=run(variants[0],edits,flags,pings,beams,mode,version,true);
    auto b=run(variants[1],edits,flags,pings,beams,mode,version,true);
    auto c=run(variants[2],edits,flags,pings,beams,mode,version,true);
    compare(a,b,"clone state/ESS");compare(a,c,"candidate state/ESS");
    if(!a.stream.empty())nonempty_streams++;
    cases++;
  }
  if(nonempty_streams==0)return 2;
  std::printf("STATE_ESS parity=PASS cases=%d nonempty_streams=%d\n",cases,nonempty_streams);
  constexpr int npings=4096;
  std::vector<Ping> pings;
  for(int p=0;p<npings;p++)pings.push_back({epoch+p*.25,0});
  const int orders[6][3]={{0,1,2},{1,2,0},{2,0,1},{2,1,0},{1,0,2},{0,2,1}};
  int rows=0;
  for(int beams:{128,512,1024})for(int density:{0,1,2,4,7,8,16,64,256}){
    if(density>beams)continue;
    std::vector<char> flags(static_cast<size_t>(npings)*beams,MB_FLAG_NONE);
    std::vector<mb_edit_struct> edits;
    for(int p=0;p<npings;p++)for(int j=0;j<density;j++){
      bool duplicate=j>0 && j%11==0;
      int b=(p*13+(duplicate?j-1:j)*17)%beams;
      edits.push_back({pings[p].t,b,duplicate?MBP_EDIT_UNFLAG:MBP_EDIT_FILTER,0});
    }
    for(int mode:modes){
      std::array<std::vector<double>,3> times;
      for(auto f:variants)run(f,edits,flags,pings,beams,mode,3,false);
      for(auto& order:orders){
        std::array<Result,3> out;
        for(int k:order)out[k]=run(variants[k],edits,flags,pings,beams,mode,3,false);
        compare(out[0],out[1],"timed clone");compare(out[0],out[2],"timed candidate");
        for(int k=0;k<3;k++)times[k].push_back(out[k].ms);
      }
      double a=median(times[0]),b=median(times[1]),c=median(times[2]);
      auto range=[](const std::vector<double>& t){return *std::max_element(t.begin(),t.end())-*std::min_element(t.begin(),t.end());};
      std::printf("BENCH beams=%d events=%d mode=%d baseline_ms=%.6f clone_ms=%.6f candidate_ms=%.6f clone_speedup=%.3f candidate_speedup=%.3f baseline_range=%.6f clone_range=%.6f candidate_range=%.6f parity=PASS\n",
        beams,density,mode,a,b,c,a/b,a/c,range(times[0]),range(times[1]),range(times[2]));
      std::fflush(stdout);rows++;
    }
  }
  std::printf("BENCHMARK_COMPLETE rows=%d parity=PASS\n",rows);
  return rows==78?0:3;
}
