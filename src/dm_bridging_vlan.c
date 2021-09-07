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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <debug/sahtrace.h>

#include "bridging.h"
#include "dm_bridging_vlan.h"
#include "bridging_utils.h"
#include "bridging_soc_utils.h"

#define ME "vlan-bridging"

static int _vlanport_disable(UNUSED amxd_object_t* templ,
                             amxd_object_t* instance,
                             UNUSED void* priv) {
    amxd_status_t rv = amxd_status_unknown_error;
    SAH_TRACE_FATAL("Disabling vlanport %s", amxd_object_get_name(instance, AMXD_OBJECT_NAMED));
    rv = amxd_object_set_value(bool, instance, "Enable", false);
    rv |= amxd_object_set_value(cstring_t, instance, "VLAN", "");

    SAH_TRACE_FATAL("Disabling vlanport %s, rv %d", amxd_object_get_name(instance, AMXD_OBJECT_NAMED), rv);

    return rv;
}

void _bridging_vlan_deleted(UNUSED const char* const sig_name,
                            const amxc_var_t* const data,
                            UNUSED void* const priv) {

    amxc_llist_t paths;
    amxc_string_t spath;
    amxd_object_t* vlan_templ_obj = amxd_dm_signal_get_object(bridge_get_dm(), data);

    amxc_string_init(&spath, 0);
    amxc_llist_init(&paths);

    amxc_string_setf(&spath, ".^.VLANPort.[VLAN == 'Device.%s%d.']", GETP_CHAR(data, "path"), GETP_INT32(data, "index"));
    SAH_TRACE_FATAL("search path %s", amxc_string_get(&spath, 0));
    amxd_object_for_all(vlan_templ_obj, amxc_string_get(&spath, 0), _vlanport_disable, NULL);

    amxc_llist_clean(&paths, amxc_string_list_it_free);
    amxc_string_clean(&spath);
    amxc_var_dump(data, STDOUT_FILENO);
    fflush(stdout);

}

void _bridging_vlanport_added(UNUSED const char* const sig_name,
                              const amxc_var_t* const data,
                              UNUSED void* const priv) {
    vlanport_info_t* vlanport = NULL;
    amxd_object_t* vlanport_templ_obj = amxd_dm_signal_get_object(bridge_get_dm(), data);
    amxd_object_t* vlanport_obj = amxd_object_get_instance(vlanport_templ_obj, NULL, GET_UINT32(data, "index"));

    when_null_trace(vlanport_obj, exit, ERROR, "could not find the vlanport object");
    vlanport_info_new(&vlanport, vlanport_obj);
    vlanport->port_obj = get_object_from_device_path(GETP_CHAR(data, "parameters.Port"));
    vlanport->vlan_obj = get_object_from_device_path(GETP_CHAR(data, "parameters.VLAN"));
    vlanport->bridge_obj = amxd_object_get_parent(vlanport_templ_obj);
    vlanport->vlan_name = amxd_object_get_cstring_t(vlanport->vlan_obj, "Name", NULL);

    vlanport_obj->priv = vlanport;

    if(GETP_BOOL(data, "parameters.Enable")) {
        mod_bridge_vlanport_add(vlanport);
    }
exit:
    return;
}

void _bridging_vlanport_enable_changed(UNUSED const char* const sig_name,
                                       const amxc_var_t* const data,
                                       UNUSED void* const priv) {
    vlanport_info_t* vlanport = NULL;
    amxd_object_t* vlanport_obj = amxd_dm_signal_get_object(bridge_get_dm(), data);
    when_null(vlanport_obj, exit);
    SAH_TRACE_FATAL("vlanport path %s", amxd_object_get_path(vlanport_obj, AMXD_OBJECT_NAMED));
    vlanport = vlanport_obj->priv;
    when_null_trace(data, exit, ERROR, "data can not be NULL, change not applied");

    if(GETP_BOOL(data, "parameters.Enable.to")) {
        SAH_TRACE_FATAL("enable");
        mod_bridge_vlanport_add(vlanport);
    } else {
        SAH_TRACE_FATAL("disable");
        mod_bridge_vlanport_remove(vlanport);
    }
exit:
    return;
}

void _bridging_vlanport_changed(UNUSED const char* const sig_name,
                                const amxc_var_t* const data,
                                UNUSED void* const priv) {
    vlanport_info_t* vlanport = NULL;
    amxd_object_t* vlanport_obj = amxd_dm_signal_get_object(bridge_get_dm(), data);
    bool enabled = amxd_object_get_bool(vlanport_obj, "Enable", NULL);

    when_null_trace(vlanport_obj, exit, ERROR, "could not find the vlanport object");
    vlanport = vlanport_obj->priv;

    // If the vlanport is enabled, the current config should be removed first
    if(enabled) {
        mod_bridge_vlanport_remove(vlanport);
    }

    if(GETP_CHAR(data, "parameters.Port.to") != NULL) {
        vlanport->port_obj = get_object_from_device_path(GETP_CHAR(data, "parameters.Port.to"));
    }
    if(GETP_CHAR(data, "parameters.VLAN.to")) {
        vlanport->vlan_obj = get_object_from_device_path(GETP_CHAR(data, "parameters.VLAN.to"));
        vlanport->vlan_name = amxd_object_get_cstring_t(vlanport->vlan_obj, "Name", NULL);
    }

    // If the vlanport is enabled, the new config should be added
    if(enabled) {
        mod_bridge_vlanport_add(vlanport);
    }

exit:
    return;
}


void _bridging_vlan_renamed(UNUSED const char* const sig_name,
                            const amxc_var_t* const data,
                            UNUSED void* const priv) {
    vlanport_info_t* vlanport = NULL;
    amxd_object_t* vlanport_obj = amxd_dm_signal_get_object(bridge_get_dm(), data);
    bool enabled = amxd_object_get_bool(vlanport_obj, "Enable", NULL);

    when_null_trace(vlanport_obj, exit, ERROR, "could not find the vlanport object");
    vlanport = vlanport_obj->priv;

    // If the vlanport is enabled, the current config should be removed first
    if(enabled) {
        mod_bridge_vlanport_remove(vlanport);
    }

    if(GETP_CHAR(data, "parameters.Name.to") != NULL) {
        vlanport->vlan_name = strndup(GETP_CHAR(data, "parameters.Name.to"), 64);
    }

    // If the vlanport is enabled, the new config should be added
    if(enabled) {
        mod_bridge_vlanport_add(vlanport);
    }

exit:
    return;
}