"""Keep MPSL as the sole RADIO IRQ owner in the two Velvet BLE images."""
import re


def patch_radio(driver, timeslot):
    sdk = driver.read_text()
    ts = timeslot.read_text()
    # The pinned SDK exports the ESB ISR for MPSL's SIGNAL_RADIO dispatcher.
    # Leave EVT and TIMER2 attached to ESB. Even a transient RADIO reconnect
    # would replace MPSL's ISR and change its priority across slot boundaries.
    if ('void *__ptr__radio_dynamic_irq_handler = &radio_dynamic_irq_handler;' not in sdk
            or 'MPSL_TIMESLOT_SIGNAL_RADIO:' not in ts
            or 'radio_irq_handler(NULL);' not in ts):
        raise ValueError('Missing MPSL to ESB interrupt forwarding')
    for operation, count in [('ARM_IRQ_DIRECT_DYNAMIC_CONNECT', 1),
                             ('irq_connect_dynamic', 1), ('irq_disable', 1),
                             ('irq_enable', 3)]:
        pattern = rf'(?m)^[ \t]*{operation}\(ESB_RADIO_IRQ_NUMBER\b[^;]*;\n'
        sdk, removed = re.subn(pattern, '', sdk)
        if removed != count:
            raise ValueError(f'Unexpected ESB RADIO {operation} count: {removed}')
    # A late event after ESB shutdown must not disable the next BLE IRQ.
    disable = 'NVIC_DisableIRQ(RADIO_IRQn);'
    if ts.count(disable) != 1:
        raise ValueError('Unexpected timeslot IRQ cleanup')
    # The legacy static IRQ branch is compiled out by CONFIG_ESB_DYNAMIC_INTERRUPTS.
    remaining = [line.strip() for line in sdk.splitlines()
                 if 'ESB_RADIO_IRQ_NUMBER' in line or 'RADIO_IRQn' in line]
    if any(not line.startswith(('NVIC_ClearPendingIRQ(', 'IRQ_DIRECT_CONNECT('))
           for line in remaining):
        raise ValueError('Unexpected direct RADIO ownership in the SDK')
    for irq in ('ESB_EVT_IRQ_NUMBER', 'ESB_TIMER_IRQ'):
        if f'irq_connect_dynamic({irq},' not in sdk:
            raise ValueError(f'Missing ESB interrupt: {irq}')
    driver.write_text(sdk)
    timeslot.write_text(ts.replace(disable, '/* MPSL retains RADIO for BLE. */'))
