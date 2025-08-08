/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include <stdlib.h>
#include <string.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "bridging.h"
#include "bridging_utils.h"
#include "bridging_soc_utils.h"
#include "bridging_stp.h"

#define ME "stp_utils"

static int configure_stp_port_cb(UNUSED amxd_object_t* port_templ, amxd_object_t* port_obj, void* bridge_priv) {
    port_info_t* port_info = NULL;
    bridge_info_t* bridge_info = bridge_priv;
    amxc_var_t args;
    amxc_var_t ret;
    int rv = -1;

    amxc_var_init(&ret);
    amxc_var_init(&args);

    when_null_trace(port_obj, exit, ERROR, "Port object is NULL");
    when_null_trace(bridge_info, exit, ERROR, "Bridge private data is NULL");

    port_info = port_obj->priv;
    when_null_trace(port_info, exit, INFO, "Port '%s' not yet ready to configure STP", port_obj->name);

    when_str_empty(bridge_info->bridge_name, exit);
    when_str_empty(port_info->netdev_intf, exit);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "bridge_name", bridge_info->bridge_name);
    amxc_var_add_key(cstring_t, &args, "port_name", port_info->netdev_intf);
    amxc_var_add_key(bool, &args, "p2p", true);

    when_failed_trace(mod_bridging_execute_stp_function("modify-port-p2p", bridge_info->bridge_obj, &args, &ret),
                      exit, ERROR, "Failed to set port %s on bridge %s as point-to-point link",
                      port_info->netdev_intf, bridge_info->bridge_name);

    rv = 0;

exit:
    amxc_var_clean(&ret);
    amxc_var_clean(&args);
    return rv;
}

static void configure_stp_ports(amxd_object_t* bridge_obj) {
    when_null_trace(bridge_obj, exit, ERROR, "Bridge object is NULL");
    when_null_trace(bridge_obj->priv, exit, ERROR, "Bridge private data is NULL");
    amxd_object_for_all(bridge_obj, ".Port.[ForceSTPPointToPoint == 1].", configure_stp_port_cb, bridge_obj->priv);

exit:
    return;
}

bool stp_require_port_config(port_info_t* port) {
    bool ret = false;

    when_null(port, exit);
    ret = is_stp_enabled(port->bridge_obj) && amxd_object_get_value(bool, port->port_obj, "ForceSTPPointToPoint", NULL);
exit:
    return ret;
}

void mod_configure_stp_port(port_info_t* port_info) {
    amxd_object_t* bridge_obj = NULL;

    when_null(port_info, exit);
    bridge_obj = port_info->bridge_obj;
    when_null(bridge_obj, exit);

    configure_stp_port_cb(NULL, port_info->port_obj, bridge_obj->priv);

exit:
    return;
}

/**
 * @brief Apply the STP configuration for the given bridge
 * @param bridge_obj pointer bridge object for which to apply the STP configuration
 * @param args htable containing the STP parameters, is allowed to be NULL
 */
void mod_configure_stp(amxd_object_t* bridge_obj, amxc_var_t* args) {
    SAH_TRACEZ_IN(ME);
    amxc_var_t ret;
    const char* status = NULL;
    amxd_trans_t trans;
    amxd_object_t* stp_obj = NULL;

    amxc_var_init(&ret);
    amxd_trans_init(&trans);

    when_null_trace(bridge_obj, exit, ERROR, "Bridge object is NULL");
    when_true(!is_stp_enabled(bridge_obj) && args == NULL, exit);

    if(mod_bridging_execute_stp_function("modify-bridge-stp", bridge_obj, args, &ret) != 0) {
        status = "Error";
    } else {
        status = GET_CHAR(&ret, "Status");
    }

    configure_stp_ports(bridge_obj);

    stp_obj = amxd_object_findf(bridge_obj, ".STP.");
    when_null_trace(stp_obj, exit, ERROR, "STP object is NULL");

    amxd_trans_select_object(&trans, stp_obj);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_set_value(cstring_t, &trans, "Status", status);
    when_failed_trace(amxd_trans_apply(&trans, bridge_get_dm()), exit, ERROR, "Failed to apply transaction");

exit:
    amxc_var_clean(&ret);
    amxd_trans_clean(&trans);
    SAH_TRACEZ_OUT(ME);
    return;
}

bool is_stp_enabled(amxd_object_t* bridge_obj) {
    bool ret = false;

    when_null(bridge_obj, exit);
    ret = amxd_object_get_value(bool, bridge_obj, "STP.Enable", NULL);

exit:
    return ret;
}
