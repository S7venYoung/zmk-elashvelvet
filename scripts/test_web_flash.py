"""Compile the actual writer and patched erase operation with fault injection."""
from pathlib import Path
import importlib.util, subprocess, tempfile
ROOT=Path(__file__).resolve().parents[1]
def function(source,name):
    start=source.index(name)
    start=source.rfind('\n',0,start)+1
    end=source.index('{',start)+1
    level=1
    while level:
        if source[end]=='{':level+=1
        elif source[end]=='}':level-=1
        end+=1
    return source[start:end]
source=(ROOT/'src/display/web_theme.c').read_text()
commit=function(source,'static int commit_panel(')
hook=function(source,'int velvet_web_flash_slice(')
header=str(ROOT/'src/display/common/web_transfer.h')
fixture=r'''
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "HEADER"
#include <sys/types.h>
#define VT_SIDE 0
struct device {int dummy;};static struct device device;
static _Alignas(8) uint8_t storage[2][4096];
static const struct vt_record *banks[2]={(void*)storage[0],(void*)storage[1]},*active;
static int erasing_theme,installed,panel_mutex;
static int slices,writes,erases,yields,stop_at,fail_at,busy,corrupt;
static int k_uptime_get_32(void){return 0;}
#define K_FOREVER 0
#define K_MSEC(n) (n)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define FIXED_PARTITION_DEVICE(x) (&device)

#define VELVET_SLOT_A_START 0x27000
#define VT_BASE 0x61000
#define VT_END 0x63000
static struct {uint32_t magic,version,count;struct {uint32_t base,length;}image[2];} table={
 VELVET_META_MAGIC,1,2,{{VELVET_SLOT_A_START,0x30000},{VT_END,0x30000}}};
#undef VELVET_SELECTOR_META
#define VELVET_SELECTOR_META ((uintptr_t)&table)
/* The firmware table's field offsets are taken from its actual definition. */
static void atomic_set(int *p,int v){*p=v;}
static int atomic_get(int *p){return *p;}
static bool velvet_web_idle(unsigned ms){assert(ms==2000);return !busy;}
static void k_sleep(unsigned ms){assert(ms==3);if(++yields==stop_at)busy=1;}
static void k_mutex_lock(int *p,int timeout){(void)p;(void)timeout;}
static void k_mutex_unlock(int *p){(void)p;}
static bool device_is_ready(const struct device *p){return p==&device;}
HOOK
static int flash_erase(const struct device *p,off_t addr,unsigned n){
 assert(p==&device&&n==4096);erases++;
 for(int i=0;i<40;i++){slices++;int rc=velvet_web_flash_slice(VT_BASE);if(rc)return rc;}
 memset((void*)addr,255,n);return 0;
}
static int flash_write(const struct device *p,off_t addr,const void *bytes,unsigned n){
 assert(p==&device && n<=32 && !(n%4));writes++;
 if(writes==fail_at)return -EIO;
 memcpy((void*)addr,bytes,n);if(corrupt&&n!=4)((uint8_t*)addr)[0]^=1;
 return 0;
}
COMMIT
static void reset(void){slices=writes=erases=yields=stop_at=fail_at=busy=corrupt=0;}
int main(void){
 struct vt_record r={.magic=VT_MAGIC,.size=VT_MAX,.generation=8,
 .data={1,0,0,4,64,0,96,68,255,0,255,0,255,0,255,0}};
 r.crc=velvet_crc32(r.data,r.size);memset(storage,255,sizeof(storage));
 memcpy(storage[0],&r,sizeof(r));active=banks[0];r.data[16]=128;r.crc=velvet_crc32(r.data,r.size);
 stop_at=3;assert(commit_panel(&r)==VT_BUSY && active==banks[0] && vt_valid(active,0));
 assert(slices==3 && !erasing_theme);reset();
 stop_at=43;assert(commit_panel(&r)==VT_BUSY && active==banks[0] && vt_valid(active,0));
 assert(writes==2 && !vt_valid(banks[1],0));reset();
 fail_at=2;assert(commit_panel(&r)==VT_STORAGE && vt_valid(active,0));reset();
 corrupt=1;assert(commit_panel(&r)==VT_STORAGE && vt_valid(active,0));reset();
 assert(commit_panel(&r)==VT_OK && active==banks[1] && vt_valid(active,0) && installed);
 assert(active->generation==9 && active->crc==r.crc && vt_valid(banks[0],0));reset();
 assert(commit_panel(&r)==VT_OK && !erases && !writes);reset();
 busy=1;r.data[16]^=3;r.crc=velvet_crc32(r.data,r.size);
 assert(commit_panel(&r)==VT_BUSY && !erases && !writes && vt_valid(active,0));reset();
 erasing_theme=1;assert(!velvet_web_flash_slice(0xe2000)&&!yields);erasing_theme=0;
 puts("Actual theme writer preserves active bank on typing, erase/write faults and corruption");
 return k_uptime_get_32();
}
'''
# Use the real selector ABI, including the fields between image records.
fixture=fixture.replace('static struct {uint32_t magic,version,count;struct {uint32_t base,length;}image[2];} table={\n VELVET_META_MAGIC,1,2,{{VELVET_SLOT_A_START,0x30000},{VT_END,0x30000}}};',
'''static struct velvet_image_table table={.magic=VELVET_META_MAGIC,.version=1,.count=2,
 .image={{.base=VELVET_SLOT_A_START,.length=0x30000},{.base=VT_END,.length=0x30000}}};''')
with tempfile.TemporaryDirectory() as temp:
    path=Path(temp)/'test.c'
    path.write_text(fixture.replace('HEADER',header).replace('HOOK',hook).replace('COMMIT',commit))
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',str(path),'-o',str(path.with_suffix(''))],check=True)
    subprocess.run([str(path.with_suffix(''))],check=True)
# In CI supply the actual Zephyr tree; locally use the same pinned upstream file.
import sys
if len(sys.argv)>1:
    spec=importlib.util.spec_from_file_location('theme',ROOT/'esb/theme.py')
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    with tempfile.TemporaryDirectory() as temp:
        path=Path(temp)/'soc_flash_nrf.c'
        path.write_bytes(Path(sys.argv[1]).read_bytes());module.patch_flash(path)
        erase=function(path.read_text(),'static int erase_op(')
        # The early forward declaration isn't a function body.
        erase=function(path.read_text()[path.read_text().index('extern int velvet_web_flash_slice'):],
                       'static int erase_op(')
        assert 'velvet_web_flash_slice(e_ctx->flash_addr)' in erase
        print('Pinned NVMC erase loop accepts the bounded theme hook')
