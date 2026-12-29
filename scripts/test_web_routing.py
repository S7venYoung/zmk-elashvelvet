"""Exercise the generated Nano routing guard, including the shared Pad pipe."""
from pathlib import Path
import ast, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'esb/adapter.py').read_text())
patches=[n for n in ast.walk(tree) if isinstance(n,ast.Call) and isinstance(n.func,ast.Name)
         and n.func.id=='swap' and len(n.args)>2 and isinstance(n.args[1],ast.Constant)
         and n.args[1].value=='    if (esb_link_pipe_is_relay(source)) {']
assert len(patches)==1
patch=ast.literal_eval(patches[0].args[2])
source=Path(sys.argv[1]).read_text() if len(sys.argv)>1 else '''static int central_send_command(uint8_t source, struct command command) {
    if (esb_link_pipe_is_relay(source)) {return 0;}
    return esb_link_stage_reply(source,(const uint8_t*)&command,sizeof(command));
}'''
a=source.index('static int central_send_command(');b=source.index('{',a)+1;level=1
while level:
    if source[b]=='{':level+=1
    elif source[b]=='}':level-=1
    b+=1
source=source[a:b]
if patch not in source:source=source.replace('    if (esb_link_pipe_is_relay(source)) {',patch)
source=source.replace('struct zmk_split_transport_central_command','struct command')
fixture=r'''
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define ZMK_SPLIT_TRANSPORT_CENTRAL_CMD_TYPE_RELAY_EVENT 1
struct command {int type;struct {struct {struct {unsigned event_data_size;}header;char event_type[12];uint8_t event_data[24];}relay_event;}data;};
static unsigned mask;
static bool esb_link_pipe_is_relay(uint8_t source){(void)source;return false;}
static inline bool wire_central_owns_pipe(uint8_t source){(void)source;return false;}
static inline int wire_central_send(const uint8_t*p,unsigned n){(void)p;(void)n;return 0;}
static int esb_link_stage_reply(uint8_t source,const uint8_t*p,unsigned n){(void)p;(void)n;mask|=1<<source;return 0;}
SOURCE
static void broadcast(struct command c){mask=0;for(unsigned i=0;i<3;i++)central_send_command(i,c);}
int main(void){
 struct command c={.type=1};strcpy(c.data.relay_event.event_type,"vt1");
 memcpy(c.data.relay_event.event_data,"VT\1",3);c.data.relay_event.header.event_data_size=23;
 c.data.relay_event.event_data[4]=0;broadcast(c);assert(mask==1);
 c.data.relay_event.event_data[4]=1;broadcast(c);assert(mask==2);
 c.data.relay_event.event_data[4]=2;broadcast(c);assert(!mask);
 c.data.relay_event.event_data[4]=0;c.data.relay_event.header.event_data_size=10;broadcast(c);assert(!mask);
 c.data.relay_event.header.event_data_size=11;c.data.relay_event.event_data[2]=2;broadcast(c);assert(!mask);
 strcpy(c.data.relay_event.event_type,"kmsyncr");c.data.relay_event.event_data[0]=2;broadcast(c);assert(mask==4);
 c.data.relay_event.event_data[0]=1;broadcast(c);assert(mask==2);
 strcpy(c.data.relay_event.event_type,"dash");broadcast(c);assert(mask==3);
 puts("Nano routes theme packets to one hand, preserves keymap replies and excludes Pad");
}
'''
with tempfile.TemporaryDirectory() as temp:
 p=Path(temp)/'test.c';p.write_text(fixture.replace('SOURCE',source))
 subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',str(p),'-o',str(p.with_suffix(''))],check=True)
 subprocess.run([str(p.with_suffix(''))],check=True)
