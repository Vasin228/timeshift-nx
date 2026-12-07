#include "sdk_tiling_host.h"
#include "device_registry.h"
#include "perf_breakdown.h"
#include "renut_engine/gpu/sa2_setter_marks.h"
#include <rex/ppc.h>
#include <cstdio>
#include <exception>

REX_EXTERN(__imp__sub_8264B8C0);
REX_EXTERN(__imp__sub_8264BD58);
REX_EXTERN(__imp__sub_8264B750);
namespace {
bool Owned(uint32_t device){return timeshift::renderer::DeviceLifecycleHooksEnabled()&&timeshift::renderer::DeviceRegistryRuntime().Contains(device);}
}
REX_EXTERN(sub_8264B8C0){
  try {
    if(Owned(ctx.r3.u32)){
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t0=timeshift::telemetry::NowTicks();
#endif
      timeshift::renderer::NativeBeginTiling(ctx,base,timeshift::renderer::DeviceRegistryRuntime());
      sa2::renut::MarkAll();
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t1=timeshift::telemetry::NowTicks();
      timeshift::telemetry::g_ticks_tiling.fetch_add(t1>t0?(t1-t0):0,std::memory_order_relaxed);
      timeshift::telemetry::g_count_tiling.fetch_add(1,std::memory_order_relaxed);
#endif
    }
    else __imp__sub_8264B8C0(ctx,base);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "[tiling] BeginTiling EXCEPTION: %s\n", e.what());
    std::fflush(stderr);
  }
}
REX_EXTERN(sub_8264BD58){
  try {
    if(Owned(ctx.r3.u32)){
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t0=timeshift::telemetry::NowTicks();
#endif
      timeshift::renderer::NativeEndTiling(ctx,base,timeshift::renderer::DeviceRegistryRuntime());
      sa2::renut::MarkAll();
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t1=timeshift::telemetry::NowTicks();
      timeshift::telemetry::g_ticks_tiling.fetch_add(t1>t0?(t1-t0):0,std::memory_order_relaxed);
      timeshift::telemetry::g_count_tiling.fetch_add(1,std::memory_order_relaxed);
#endif
    }
    else __imp__sub_8264BD58(ctx,base);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "[tiling] EndTiling EXCEPTION: %s\n", e.what());
    std::fflush(stderr);
  }
}
REX_EXTERN(sub_8264B750){
  try {
    if(Owned(ctx.r3.u32)){
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t0=timeshift::telemetry::NowTicks();
#endif
      timeshift::renderer::NativeSetPredication(ctx,base,timeshift::renderer::DeviceRegistryRuntime());
      sa2::renut::MarkAll();
#if TIMESHIFT_DETAILED_TELEMETRY
      const uint64_t t1=timeshift::telemetry::NowTicks();
      timeshift::telemetry::g_ticks_tiling.fetch_add(t1>t0?(t1-t0):0,std::memory_order_relaxed);
      timeshift::telemetry::g_count_tiling.fetch_add(1,std::memory_order_relaxed);
#endif
    }
    else __imp__sub_8264B750(ctx,base);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "[tiling] SetPredication EXCEPTION: %s\n", e.what());
    std::fflush(stderr);
  }
}
