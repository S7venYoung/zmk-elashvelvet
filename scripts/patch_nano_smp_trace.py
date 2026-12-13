"""Nano-only Zephyr diagnostic hooks. Never collect key material or PDU contents."""
import sys
from pathlib import Path

def patch(root):
    host = Path(root) / "subsys/bluetooth/host"
    path = host / "smp.c"
    text = path.read_text()
    if "velvet_smp_trace" in text:
        return
    def once(anchor, replacement):
        nonlocal text
        if text.count(anchor) != 1:
            raise ValueError(f"Unexpected Zephyr SMP source: {anchor}")
        text = text.replace(anchor, replacement)

    anchor = "struct bt_smp {"
    once(anchor, """/* Per live connection: 0x10 RX opcode, 0x20 local failure,
 * 0x40 peer failure, 0x80 timeout. Low nibble is SMP opcode/reason. */
static atomic_t velvet_smp_trace[CONFIG_BT_MAX_CONN];
uint8_t velvet_smp_status(struct bt_conn *conn, bool reset);
uint8_t velvet_smp_status(struct bt_conn *conn, bool reset)
{
    atomic_t *entry = &velvet_smp_trace[bt_conn_index(conn)];
    return reset ? atomic_set(entry, 0) : atomic_get(entry);
}
static void velvet_smp_note(struct bt_conn *conn, uint8_t code)
{
    if (conn) atomic_set(&velvet_smp_trace[bt_conn_index(conn)], code);
}

""" + anchor)
    # Skip the BR/EDR handlers which share these log statements.
    split = text.index("static int smp_error(struct bt_smp *smp, uint8_t reason)\n{")
    prefix, text = text[:split], text[split:]
    marker = 'LOG_DBG("Received SMP code 0x%02x len %u", hdr->code, buf->len);'
    once(marker, marker + '\n\tvelvet_smp_note(chan->conn, 0x10 | (hdr->code & 15));')
    marker = 'LOG_ERR("pairing failed (peer reason 0x%x)", req->reason);'
    once(marker, marker + '\n\tvelvet_smp_note(conn, 0x40 | (req->reason & 15));')
    marker = "static int smp_error(struct bt_smp *smp, uint8_t reason)\n{"
    once(marker, marker + '\n\tvelvet_smp_note(smp->chan.chan.conn, 0x20 | (reason & 15));')
    text = prefix + text
    marker = 'smp_pairing_complete(smp, BT_SMP_ERR_UNSPECIFIED);\n\n\t/* smp_pairing_complete clears flags'
    once(marker, 'velvet_smp_note(smp->chan.chan.conn, 0x80);\n\t' + marker)
    path.write_text(text)

if __name__ == "__main__":
    patch(sys.argv[1])
