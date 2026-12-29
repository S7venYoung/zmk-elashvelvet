"""Let Velvet's theme writer yield between 2ms NVMC erase slices.

Applied only in the two ESB hand builds. Other flash clients retain the
Zephyr API, serialization and behavior, and the Nano driver is unchanged.
"""
def patch_flash(path):
    source=path.read_text()
    head='static int erase_op(void *context)\n{'
    body='\tdo {\n\t\tif (SUSPEND_POFWARN()) {'
    assert source.count(head)==1 and source.count(body)==1, path
    source=source.replace(head, 'extern int velvet_web_flash_slice(uint32_t address);\n\n'+head)
    source=source.replace(body, '''\tdo {
#if defined(CONFIG_SOC_FLASH_NRF_PARTIAL_ERASE) && defined(CONFIG_SOC_FLASH_NRF_RADIO_SYNC_NONE)
\t\tint gate = velvet_web_flash_slice(e_ctx->flash_addr);
\t\tif (gate) return gate;
#endif
\t\tif (SUSPEND_POFWARN()) {''')
    path.write_text(source)
