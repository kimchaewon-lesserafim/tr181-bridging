%populate {
    object "Bridging.Bridge.lan" {
        parameter STPController = m4_ifelse(MSTPD, `y', `"mod-stp-mstpd"', `"mod-stp-sysfs"');
        object "STP" {
            parameter Enable = m4_ifelse(ENABLE_STP_FOR_LAN, `y', `true', `false');
        }
    }
}