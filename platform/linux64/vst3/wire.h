#ifndef ARD_VST_WIRE_H
#define ARD_VST_WIRE_H
#include <cstdint>
namespace ard_vst3 {
// Private local x86-64 IPC. No pointers or SDK-specific layout crosses the boundary.
constexpr uint32_t magic=0x41525633, block_max=1024, param_max=65536;
enum Op:uint32_t { Process=1, Parameter=2, Quit=3 };
struct Request {uint32_t op,frames,id,reserved;uint64_t at;double value;};
struct Reply {uint32_t tag,ok,count,latency;char cid[33],name[128],error[192];};
struct Param {uint32_t id,flags;int32_t steps;double value;char name[96];};
}
#endif
