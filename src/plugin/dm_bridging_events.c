/****************************************************************************
**
** Copyright (c) 2021 SoftAtHome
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
#include <stdio.h>

#include <debug/sahtrace.h>

#include "bridging.h"
#include "dm_bridging.h"
#include "bridging_utils.h"
#include "bridging_uci.h"

#define ME "events"

void _bridging_bridge_added(UNUSED const char* const sig_name,
                            const amxc_var_t* const data,
                            UNUSED void* const priv) {
    bridge_info_t* bridge = NULL;
    amxd_object_t* bridge_templ_obj = NULL;
    amxd_object_t* bridge_obj = NULL;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_status_t status = amxd_status_unknown_error;



    bridge_templ_obj = amxd_dm_signal_get_object(dm, data);
    when_null_error(bridge_templ_obj, "could not get bridge template object", exit);

    bridge_obj = amxd_object_get_instance(bridge_templ_obj, NULL, GET_UINT32(data, "index"));
    if(!bridge_obj) {
        SAH_TRACEZ_ERROR(ME, "could not get bridge object with index %d", GET_UINT32(data, "index"));
        goto exit;
    }
    if(bridge_obj->priv) {
        SAH_TRACEZ_INFO(ME, "priv already filled for bridge: %s", bridge_obj->name);
        goto exit;
    }

    SAH_TRACEZ_INFO(ME, "adding a bridge");
    status = bridge_info_new(&bridge);
    when_failed(status, exit);

    bridge->bridge_obj = bridge_obj;
    // Save bridge in the bridge instance priv so we can use it later
    bridge->bridge_obj->priv = bridge;

    bridge_create(bridge, bridge->bridge_obj->name, NULL);

exit:
    return;
}

amxd_status_t _bridging_bridge_removed(amxd_object_t* object,
                                       UNUSED amxd_param_t* param,
                                       amxd_action_t reason,
                                       UNUSED const amxc_var_t* const args,
                                       UNUSED amxc_var_t* const retval,
                                       UNUSED void* priv) {
    bridge_info_t* bridge = NULL;
    amxd_status_t status = amxd_status_invalid_function_argument;

    SAH_TRACEZ_INFO(ME, "removing a bridge");

    if(reason != action_object_destroy) {
        SAH_TRACEZ_ERROR(ME, "wrong reason, expected action_object_destroy(14) got %d", reason);
        status = amxd_status_invalid_action;
        goto exit;
    }

    when_null_error(object, "object can not be null, invalid argument", exit);

    // The remove function is also called for the Bridge template object, we only want to destroy
    // the instances
    if(object->type != amxd_object_instance) {
        SAH_TRACEZ_INFO(ME, "skipping bridge template, only remove instances of bridge");
        return amxd_status_ok;
    }

    when_null_error(object->priv, "object has no priv, can not destroy bridge", exit);
    bridge = (bridge_info_t*) object->priv;

    bridge_destroy(bridge);

    status = bridge_info_clean(&bridge);
exit:
    return status;
}

void _bridging_bridge_changed(UNUSED const char* const sig_name,
                              const amxc_var_t* const data,
                              UNUSED void* const priv) {
    bridge_info_t* bridge = NULL;
    amxd_object_t* calling_obj = NULL;
    amxd_dm_t* dm = bridge_get_dm();

    SAH_TRACEZ_INFO(ME, "changing a bridge");

    calling_obj = amxd_dm_signal_get_object(dm, data);
    when_null_error(calling_obj, "calling object could not be found", exit);
    when_null_error(calling_obj->priv, "object has no priv data, bridge can not be changed", exit);

    bridge = (bridge_info_t*) calling_obj->priv;
    bridge_configure(bridge);

exit:
    return;
}

void _bridging_port_added(UNUSED const char* const sig_name,
                          const amxc_var_t* const data,
                          UNUSED void* const priv) {
    amxd_dm_t* dm = bridge_get_dm();
    bridge_info_t* bridge = NULL;
    port_info_t* port = NULL;
    amxd_object_t* port_templ_obj = NULL;
    amxd_object_t* bridge_obj = NULL;
    amxd_object_t* port_obj = NULL;
    const char* intf_name = NULL;

    port_templ_obj = amxd_dm_signal_get_object(dm, data);
    when_null_error(port_templ_obj, "could not get port template object", exit);

    bridge_obj = amxd_object_get_parent(port_templ_obj);
    when_null_error(bridge_obj, "could not get bridge object", exit);

    // When loading defaults the port_added function will be called before the bridge added
    // After bridge is added this function will be called again
    when_null(bridge_obj->priv, exit);

    bridge = (bridge_info_t*) bridge_obj->priv;
    when_null_error(bridge->bridge_obj, "bridge object should not be null", exit);

    port_obj = amxd_object_get_instance(port_templ_obj, NULL, GET_UINT32(data, "index"));
    if(!port_obj) {
        SAH_TRACEZ_ERROR(ME, "could not get port object with index %d", GET_UINT32(data, "index"));
        goto exit;
    }
    if(port_obj->priv) {
        SAH_TRACEZ_INFO(ME, "priv already filled for port: %s", port_obj->name);
        goto exit;
    }
    SAH_TRACEZ_INFO(ME, "adding a port");
    intf_name = GETP_CHAR(data, "parameters.Name");
    if(!intf_name || !*intf_name) {
        SAH_TRACEZ_ERROR(ME, "interface name can not be null or empty");
        goto exit;
    }
    port_info_new(&port, bridge->bridge_obj, intf_name);
    port->port_obj = port_obj;

    // Save port in the port instance priv so we can use it later
    port->port_obj->priv = port;

exit:
    return;
}

amxd_status_t _bridging_port_removed(amxd_object_t* object,
                                     UNUSED amxd_param_t* param,
                                     amxd_action_t reason,
                                     UNUSED const amxc_var_t* const args,
                                     UNUSED amxc_var_t* const retval,
                                     UNUSED void* priv) {
    port_info_t* port = NULL;
    amxd_status_t status = amxd_status_invalid_function_argument;

    if(reason != action_object_destroy) {
        SAH_TRACEZ_ERROR(ME, "Wrong reason, expected action_object_destroy(14) got %d", reason);
        status = amxd_status_invalid_action;
        goto exit;
    }

    when_null_error(object, "object can not be null, invalid argument", exit);

    SAH_TRACEZ_INFO(ME, "Removing port: %s", object->name);

    // The remove function is also called for the Port template object, we only want to destroy
    // the instances
    if(object->type != amxd_object_instance) {
        SAH_TRACEZ_INFO(ME, "Skipping port template, only remove instances of port");
        return amxd_status_ok;
    }

    when_null_error(object->priv, "Object has no priv, can not destroy port", exit);
    port = (port_info_t*) object->priv;

    status = port_info_clean(&port);
exit:
    return status;
}
