#ifndef CAPTURE12_H
#define CAPTURE12_H
#ifdef interface
#undef interface   /* SDK objbase macro; CAP_EVENT has a field of that name */
#endif
#include "n39_snapshot.h"
#include "n55_candidate.h"
#include "preflight77.h"
#define CAP_MAGIC 0x43505431UL
#define CAP_VERSION 11
#define CAP_INFO 0x00222010UL
#define CAP_ARM 0x00222014UL
#define CAP_STOP 0x00222018UL
#define CAP_STEP 0x00222020UL  /* USB98: input DWORD = handshake step 0..7 */
#define CAP_ACC 0x00222024UL   /* USB99: open accessory bulk pipes, send AA VERSION_REQUEST */
#define CAP_SEND 0x00222028UL  /* USB100: input = bytes for bulk OUT (<=4096) */
#define CAP_RECV 0x0022202CUL  /* USB100: output = ACC_IO_HEAD + bulk IN bytes */
enum {ACC_IDLE,ACC_BOUND,ACC_GONE,ACC_FAULT};
#define CAP_MAX 96
#define CAP_PROFILE_MAX 8
#define CAP_CONFIG_MAX 512
#define S98_STEPS 8
/* Step states (S98_*): */
enum {S98_IDLE,S98_QUEUED,S98_GUARD_FAIL,S98_CHECK_FAIL,S98_ALLOC_FAIL,S98_CHANGED,
      S98_RUNNING,S98_SUBMIT_FAIL,S98_SUBMITTED,S98_DONE,S98_BAD_CALLBACK};
/* Event flags: 1=object, 2=ivars, 4=device descriptor copied,
  8=VID/PID validated, 16=interface descriptor validated, 32=copy/range error,
 64=configuration retention/copy error or profile capacity reached. */
typedef struct {DWORD tick,node,flags,raw[17],ivars[12];BYTE device[20],interface[12];} CAP_EVENT;
typedef struct {DWORD first_tick,last_tick,observations,node,usb,config_ptr,total,copied,flags;BYTE device[20],config[CAP_CONFIG_MAX];} CAP_PROFILE;
/* One AOA request. Copies taken under the stack semaphore. */
typedef struct {
 DWORD state,create_rc,enqueue_rc,guard_gate,guard_tid,guard_a,guard_b,check_rc,submit_rc,xfer;
 DWORD usb_status,actual,length;BYTE setup[8],reply[4];
} CAP_STEP_REPORT;
typedef struct {
 DWORD last_request,request_status,next_step,gate_ranges,gate_bytes,gate_rva;
 DWORD semA,semB,q2thread,q2flags,q2tid,start_tid;
 CAP_STEP_REPORT step[S98_STEPS];
 /* Foreign device seen by our probe after START (read-only copy). */
 DWORD other_probes,other_node,other_vid,other_pid,other_ifnum,other_class,other_tick;
 BYTE other_device[20];
} CAP_AOA_REPORT;
/* USB99 accessory client (second Jungo registration) and AA version exchange. */
typedef struct {
 DWORD reg,reg_rc,state,node,usb,iface,attaches,detaches,probe_calls,probe_match,last_reason;
 DWORD ep_in,ep_out,mps_in,mps_out,request_status,guard_gate,guard_tid,guard_a,guard_b;
 DWORD open_in_rc,open_out_rc,pipe_in,pipe_out,xin,xout;
 DWORD in_state,in_submit,in_status,in_actual,out_state,out_submit,out_status,out_actual,closed;
 BYTE ifdesc[12],epdesc[16],reply[64];
} CAP_ACC_REPORT;
typedef struct {
 DWORD magic,version,size,status,driver_code,probe_code,module_handle,export_address;
 DWORD base,signature_count,list_address,sem_address,semaphore,registration,armed,pinned;
 DWORD last_wait,last_error,seen,events,dropped,active,reg_result,control_busy;
 DWORD ops_address,instance,register_code,unregister_code,stopped,unpin_result,arm_tick,stop_tick;
 CAP_EVENT event[CAP_MAX];
 DWORD profiles,profile_drops;CAP_PROFILE profile[CAP_PROFILE_MAX];
 struct {DWORD status;N39_SNAPSHOT snap;} ep0[CAP_MAX];
 DWORD sample_valid,generation,attaches,detaches,bound_node,accepting,retained,halted;
 DWORD diag_valid,probe_calls,attach_calls,gate_misses;
 DWORD probe_reason[N55_REASON_COUNT],attach_reason[N55_REASON_COUNT];
 N55_DIAG last_probe,last_attach;
 DWORD preflight_status;
 P77_Report preflight;
 CAP_AOA_REPORT aoa;
 CAP_ACC_REPORT acc;
} CAP_REPORT;
_Static_assert(sizeof(CAP_PROFILE)==568,"profile ABI");
_Static_assert(sizeof(CAP_EVENT)==160,"event ABI");
_Static_assert(sizeof(CAP_STEP_REPORT)==64,"step ABI");
_Static_assert(sizeof(CAP_AOA_REPORT)==48+8*64+48,"aoa ABI");
_Static_assert(sizeof(CAP_ACC_REPORT)==232,"acc ABI");
_Static_assert(sizeof(CAP_REPORT)==29824+48+8*64+48+232,"report ABI");
#endif
