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
#include <string.h>

#include <debug/sahtrace.h>

#include "bridging.h"
#include "dm_bridging_port.h"
#include "bridging_utils.h"
#include "bridging_uci.h"

#define ME "port_events"

void set_lower_layer(amxd_object_t* bridge_obj) {
    amxd_status_t rv = amxd_status_invalid_arg;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_trans_t trans;
    amxd_object_t* management_port = NULL;
    amxc_llist_t paths;
    amxc_string_t lower_layer;

    SAH_TRACEZ_INFO(ME, "setting LowerLayer");
    when_null_trace(bridge_obj, WARNING, "bridge object can not be NULL, LowerLayer not set", exit);
    management_port = amxd_object_findf(bridge_obj, ".Port.[ManagementPort == true]");
    when_null_trace(management_port, WARNING, "no management port could be found", exit);

    amxc_string_init(&lower_layer, 0);
    amxc_llist_init(&paths);
    amxd_object_resolve_pathf(bridge_obj, &paths, ".Port.[ManagementPort == false]");
    amxc_string_join_llist(&lower_layer, &paths, ',');

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, management_port);
    amxd_trans_set_value(csv_string_t, &trans, "LowerLayer", amxc_string_get(&lower_layer, 0));
    rv = amxd_trans_apply(&trans, dm);
    amxd_trans_clean(&trans);

    if(rv != amxd_status_ok) {
        SAH_TRACEZ_INFO(ME, "Failed to set LowerLayer, rv returned %d", rv);
    }
    amxc_llist_clean(&paths, amxc_string_list_it_free);
    amxc_string_clean(&lower_layer);

exit:
    return;
}
void reset_lower_layer(amxd_object_t* port_obj) {
    amxd_status_t rv = amxd_status_invalid_arg;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_trans_t trans;

    when_null_trace(port_obj, WARNING, "port object can not be NULL, LowerLayer not reset", exit);
    SAH_TRACEZ_INFO(ME, "resetting LowerLayer");

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, port_obj);
    amxd_trans_set_value(csv_string_t, &trans, "LowerLayer", "");
    rv = amxd_trans_apply(&trans, dm);

    if(rv != amxd_status_ok) {
        SAH_TRACEZ_INFO(ME, "Failed to reset LowerLayer, rv returned %d", rv);
    }
    amxd_trans_clean(&trans);

exit:
    return;
}

static void _netdev_link_state_cb(UNUSED const char* const sig_name,
                                  const amxc_var_t* const data,
                                  void* const priv) {
    port_info_t* port = NULL;
    const char* new_state = NULL;
    const char* old_state = NULL;

    when_null_trace(priv, ERROR, "no private data, should contain port", exit);
    port = (port_info_t*) priv;

    old_state = GETP_CHAR(data, "parameters.State.from");
    new_state = GETP_CHAR(data, "parameters.State.to");

    SAH_TRACEZ_INFO(ME, "trying to change %s status from %s to %s", port->port_obj->name, old_state, new_state);
    bridging_update_port_status(port, new_state);

exit:
    return;
}

void netdev_link_get_initial_state(port_info_t* port, amxb_bus_ctx_t* ctx) {
    int rv = AMXB_ERROR_UNKNOWN;
    amxc_var_t data;
    const char* new_state = NULL;
    char rel_path[100];

    memset(rel_path, 0, 100);
    amxc_var_init(&data);

    if(ctx) {
        snprintf(rel_path, sizeof(rel_path), "NetDev.Link.[Name==\"%s\"].State", port->netdev_intf);
        rv = amxb_get(ctx, rel_path, 0, &data, 1);
        new_state = GETP_CHAR(GETI_ARG(GETI_ARG(&data, 0), 0), "State");

        if(!new_state || (rv != AMXB_STATUS_OK)) {
            new_state = "Error";
        }

    } else {
        new_state = "Error";
    }

    bridging_update_port_status(port, new_state);
    amxc_var_clean(&data);
}

void netdev_link_state_subscription_new(port_info_t* port) {
    amxb_bus_ctx_t* ctx = NULL;
    char expr[200];
    memset(expr, 0, 200);

    when_null_trace(port, ERROR, "not a valid port", exit);
    when_null_trace(port->netdev_intf, ERROR, "not a valid netdev interface", exit);

    ctx = amxb_be_who_has("NetDev.Link.");
    when_null_trace(ctx, WARNING, "ctx not known, no subscription created", exit);

    snprintf(expr, sizeof(expr), "path in search_path('NetDev.Link.[Name==\"%s\"].') && "
             "contains('parameters.State')", port->netdev_intf);
    amxb_subscription_new(&(port->netdev_subscription), ctx, "NetDev.Link.",
                          expr, _netdev_link_state_cb, port);
    when_null_trace(port->netdev_subscription, WARNING, "failed to create subscription", exit)
    netdev_link_get_initial_state(port, ctx);
exit:
    return;
}

void _bridging_port_added(UNUSED const char* const sig_name,
                          const amxc_var_t* const data,
                          UNUSED void* const priv) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    amxd_dm_t* dm = bridge_get_dm();
    port_info_t* port = NULL;
    amxd_object_t* port_templ_obj = NULL;
    amxd_object_t* bridge_obj = NULL;
    amxd_object_t* port_obj = NULL;
    const char* intf_name = NULL;

    port_templ_obj = amxd_dm_signal_get_object(dm, data);
    when_null_trace(port_templ_obj, ERROR, "could not get port template object", exit);
    bridge_obj = amxd_object_get_parent(port_templ_obj);
    when_null_trace(bridge_obj, ERROR, "could not get bridge object", exit);

    port_obj = amxd_object_get_instance(port_templ_obj, NULL, GET_UINT32(data, "index"));
    if(!port_obj) {
        SAH_TRACEZ_ERROR(ME, "could not get port with index %d", GET_UINT32(data, "index"));
        goto exit;
    }
    if(port_obj->priv) {
        SAH_TRACEZ_INFO(ME, "private data already filled for port: %s", port_obj->name);
        goto exit;
    }
    SAH_TRACEZ_INFO(ME, "adding a port");
    intf_name = GETP_CHAR(data, "parameters.Name");
    if(!intf_name || !*intf_name) {
        SAH_TRACEZ_ERROR(ME, "interface name can not be null or empty");
        goto exit;
    }

    rv = port_info_new(&port, bridge_obj, intf_name);
    if(rv != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to create port_info return value: %d", rv);
        goto exit;
    }

    port->port_obj = port_obj;
    port->port_obj->priv = port;

    netdev_link_state_subscription_new(port);
    set_lower_layer(bridge_obj);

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
    amxd_status_t rv = amxd_status_invalid_function_argument;

    if(reason != action_object_destroy) {
        SAH_TRACEZ_NOTICE(ME, "Wrong reason, expected action_object_destroy(%d) got %d", action_object_destroy, reason);
        rv = amxd_status_invalid_action;
        goto exit;
    }

    when_null_trace(object, ERROR, "object can not be null, invalid argument", exit);

    SAH_TRACEZ_INFO(ME, "Removing port: %s", object->name);

    // The remove function is also called for the Port template object, we only want to destroy
    // the instances
    if(object->type != amxd_object_instance) {
        SAH_TRACEZ_INFO(ME, "Skipping port template, only remove instances of port");
        return amxd_status_ok;
    }

    when_null_trace(object->priv, WARNING, "Object has no private data, can not destroy port", exit);
    port = (port_info_t*) object->priv;

    set_lower_layer(port->bridge_obj);

    bridge_removePorts(NULL, NULL);

    rv = port_info_clean(&port);
exit:
    return rv;
}

void _bridging_port_changed(UNUSED const char* const sig_name,
                            const amxc_var_t* const data,
                            UNUSED void* const priv) {
    amxd_dm_t* dm = bridge_get_dm();
    port_info_t* port = NULL;
    amxd_object_t* port_obj = NULL;
    bool management_port;

    management_port = GETP_BOOL(data, "parameters.ManagementPort.to");

    port_obj = amxd_dm_signal_get_object(dm, data);
    when_null_trace(port_obj, ERROR, "could not get port object", exit);
    when_null_trace(port_obj->priv, ERROR, "object has no private data", exit);

    port = (port_info_t*) port_obj->priv;
    when_null_trace(port->bridge_obj, ERROR, "bridge object is NULL", exit);

    if(management_port) {
        set_lower_layer(port->bridge_obj);
    } else {
        reset_lower_layer(port_obj);
    }

exit:
    return;
}
