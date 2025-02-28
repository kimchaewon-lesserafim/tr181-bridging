/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2025 SoftAtHome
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

#include <string.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxb/amxb.h>
#include <amxb/amxb_subscription.h>
#include <netmodel/client.h>

#include "bridging.h"
#include "dm_bridging_mac_event.h"

#define ME "bridging-mac-event"

// Add the CPUPort and BridgePort parameters to the event, which are fetched from the LowerLayers
static void mac_event_add_lower_layers(port_info_t* const port, amxc_var_t* const event_params) {
    char* lowerlayers = amxd_object_get_value(cstring_t, port->port_obj, "LowerLayers", NULL);
    const char* switch_port = NULL;
    amxb_bus_ctx_t* ctx = amxb_be_who_has("Ethernet.");
    amxc_var_t ret;
    amxc_string_t path;

    amxc_var_init(&ret);
    amxc_string_init(&path, 0);
    amxc_string_setf(&path, "%s.", lowerlayers);
    amxc_string_replace(&path, "Device.", "", 1);

    amxb_get(ctx, amxc_string_get(&path, 0), 0, &ret, 5);
    amxc_var_add_key(bool, event_params, "CPUPort", GETP_BOOL(&ret, "0.0.CPUPort"));

    switch_port = GETP_CHAR(&ret, "0.0.SwitchPort");
    if((switch_port != NULL) && (*switch_port != 0)) {
        amxc_var_add_key(cstring_t, event_params, "BridgePort", switch_port);
        free(lowerlayers);
    } else {
        amxc_var_t* bridge_port = amxc_var_add_new_key(event_params, "BridgePort");
        amxc_var_push(cstring_t, bridge_port, lowerlayers);
    }

    amxc_var_clean(&ret);
    amxc_string_clean(&path);
}

static void bridging_subscription_mac_event(UNUSED const char* const sig_name,
                                            const amxc_var_t* const data,
                                            void* const priv) {
    const char* notification = GET_CHAR(data, "notification");
    port_info_t* port = (port_info_t*) priv;
    const char* event_name = "MACEvent!";
    const char* mac = NULL;
    amxc_var_t* event_params = NULL;
    amxc_var_t* bridge_intf = NULL;
    amxc_var_t event_data;

    amxc_var_init(&event_data);

    when_str_empty(notification, exit);
    when_null(port, exit);

    amxc_var_set_type(&event_data, AMXC_VAR_ID_HTABLE);
    event_params = amxc_var_add_key(amxc_htable_t, &event_data, "data", NULL);

    mac = GETP_CHAR(data, "parameters.MACAddress");
    when_str_empty_trace(mac, exit, ERROR, "BridgeTable.Entry without MACAddress");
    amxc_var_add_key(cstring_t, event_params, "MACAddress", mac);

    if(strcmp(notification, "dm:instance-added") == 0) {
        amxc_var_add_key(cstring_t, event_params, "Action", "MAC_Added");
    } else {
        amxc_var_add_key(cstring_t, event_params, "Action", "MAC_Removed");
    }
    if(port->netdev_intf != NULL) {
        amxc_var_add_key(cstring_t, event_params, "NetDevName", port->netdev_intf);
    } else {
        amxc_var_add_key(cstring_t, event_params, "NetDevName", "");
    }
    mac_event_add_lower_layers(port, event_params);

    bridge_intf = amxc_var_add_new_key(event_params, "Bridge");
    amxc_var_push(cstring_t, bridge_intf, amxd_object_get_path(port->bridge_obj, AMXD_OBJECT_INDEXED));

    SAH_TRACEZ_INFO(ME, "Emit %s %s for %s on %s port %s", event_name, notification, mac,
                    GET_CHAR(event_params, "Bridge"), GET_CHAR(event_params, "BridgePort"));
    amxd_object_send_signal(port->port_obj, event_name, &event_data, false);

exit:
    amxc_var_clean(&event_data);
    return;
}

static int bridging_mac_event_emit_initial(port_info_t* port,
                                           amxb_bus_ctx_t* ctx,
                                           amxc_string_t* path) {
    int rv = -1;
    amxc_var_t ret;
    amxc_var_t data;
    amxc_var_t* params = NULL;

    amxc_var_init(&ret);
    amxc_var_init(&data);

    when_null(port, exit);

    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &data, "notification", "dm:instance-added");
    params = amxc_var_add_key(amxc_htable_t, &data, "parameters", NULL);

    rv = amxb_get(ctx, amxc_string_get(path, 0), -1, &ret, 5);
    when_failed_trace(rv, exit, ERROR, "Failed to get %s", amxc_string_get(path, 0));

    SAH_TRACEZ_INFO(ME, "Fetched %s", amxc_string_get(path, 0));
    amxc_var_for_each(entry, GETI_ARG(&ret, 0)) {
        const char* mac = GET_CHAR(entry, "MACAddress");
        if((mac == NULL) || (*mac == 0)) {
            continue;
        }

        amxc_var_set_type(params, AMXC_VAR_ID_HTABLE);
        amxc_var_add_key(cstring_t, params, "MACAddress", mac);
        bridging_subscription_mac_event(NULL, &data, port);
    }

exit:
    amxc_var_clean(&data);
    amxc_var_clean(&ret);
    return rv;
}

static int bridging_mac_event_subscribe_switch(port_info_t* const port) {
    int rv = -1;
    amxb_bus_ctx_t* ctx = amxb_be_who_has("Ethernet.");
    const char* expr = "(notification == 'dm:instance-added') || (notification == 'dm:instance-removed')";
    char* lower_layers = NULL;
    const char* switch_port = NULL;
    amxc_string_t path;
    amxc_var_t ret;

    amxc_var_init(&ret);
    amxc_string_init(&path, 0);

    when_null(port, exit);

    lower_layers = amxd_object_get_value(cstring_t, port->port_obj, "LowerLayers", NULL);
    SAH_TRACEZ_INFO(ME, "LowerLayers of port %s is %s", amxd_object_get_name(port->port_obj, AMXD_OBJECT_NAMED), lower_layers);
    amxc_string_setf(&path, "%s.", lower_layers);
    amxc_string_replace(&path, "Device.", "", 1);

    amxb_get(ctx, amxc_string_get(&path, 0), 0, &ret, 5);
    switch_port = GETP_CHAR(&ret, "0.0.SwitchPort");
    when_str_empty_trace(switch_port, exit, INFO, "No SwitchPort found for %s", amxc_string_get(&path, 0));

    amxc_string_setf(&path, "%s.BridgeTable.Entry.", switch_port);

    SAH_TRACEZ_INFO(ME, "Subscribe to %s events for bridge %s port %s", amxc_string_get(&path, 0),
                    amxd_object_get_name(port->bridge_obj, AMXD_OBJECT_NAMED),
                    amxd_object_get_name(port->port_obj, AMXD_OBJECT_NAMED));
    rv = amxb_subscription_new(&port->mac_subscription, ctx, amxc_string_get(&path, 0), expr,
                               bridging_subscription_mac_event, port);
    when_failed_trace(rv, exit, ERROR, "Failed to create subscription for %s, expr %s",
                      amxc_string_get(&path, 0), expr);

    rv = bridging_mac_event_emit_initial(port, ctx, &path);
    when_failed_trace(rv, exit, ERROR, "Failed to get initial NetDev BridgeTable");

exit:
    free(lower_layers);
    amxc_var_clean(&ret);
    amxc_string_clean(&path);
    return rv;
}

static int bridging_mac_event_subscribe_netdev(port_info_t* port, const char* netdev_name) {
    int rv = -1;
    amxb_bus_ctx_t* ctx = amxb_be_who_has("NetDev.");
    const char* expr = "(notification == 'dm:instance-added') || (notification == 'dm:instance-removed')";
    amxc_string_t path;

    amxc_string_init(&path, 0);

    when_null(port, exit);

    amxc_string_setf(&path, "NetDev.Link.%s.BridgeTable.", netdev_name);

    SAH_TRACEZ_INFO(ME, "Subscribe to %s events for bridge %s port %s", amxc_string_get(&path, 0),
                    amxd_object_get_name(port->bridge_obj, AMXD_OBJECT_NAMED),
                    amxd_object_get_name(port->port_obj, AMXD_OBJECT_NAMED));
    rv = amxb_subscription_new(&port->mac_subscription, ctx, amxc_string_get(&path, 0), expr,
                               bridging_subscription_mac_event, port);
    when_failed_trace(rv, exit, ERROR, "Failed to create subscription for %s, expr %s",
                      amxc_string_get(&path, 0), expr);

    rv = bridging_mac_event_emit_initial(port, ctx, &path);
    when_failed_trace(rv, exit, ERROR, "Failed to get initial NetDev BridgeTable");

exit:
    amxc_string_clean(&path);
    return rv;
}

static const char* bridging_port_get_netdev_name(port_info_t* port_info) {
    char* port_path = NULL;
    const char* name = NULL;
    amxd_object_t* vlan_port = NULL;
    amxc_string_t path;

    amxc_string_init(&path, 0);

    when_null(port_info, exit);

    if(port_info->netdev_intf != NULL) {
        name = (const char*) port_info->netdev_intf;
        goto exit;
    }

    port_path = amxd_object_get_path(port_info->port_obj, AMXD_OBJECT_INDEXED);
    amxc_string_setf(&path, "Bridging.Bridge.%d.VLANPort.[Port == 'Device.%s'].",
                     amxd_object_get_index(port_info->bridge_obj),
                     port_path);

    SAH_TRACEZ_INFO(ME, "Try to get %s", amxc_string_get(&path, 0));
    vlan_port = amxd_dm_findf(bridge_get_dm(), "%s", amxc_string_get(&path, 0));
    when_null_trace(vlan_port, exit, INFO, "Failed to get %s", amxc_string_get(&path, 0));

    name = GET_CHAR(amxd_object_get_param_value(vlan_port, "Name"), NULL);
    when_str_empty(name, exit);

exit:
    free(port_path);
    amxc_string_clean(&path);

    return name;
}

static int dm_bridging_mac_event_subscribe(port_info_t* port_info) {
    int rv = 0;
    const char* netdev_name = NULL;

    when_null(port_info, exit);

    SAH_TRACEZ_INFO(ME, "Subscribe for matching port = %s",
                    amxd_object_get_name(port_info->port_obj, AMXD_OBJECT_NAMED));

    netdev_name = bridging_port_get_netdev_name(port_info);
    if(netdev_name != NULL) {
        rv = bridging_mac_event_subscribe_netdev(port_info, netdev_name);
        when_failed_trace(rv, exit, ERROR, "Failed to subscribe to NetDev");
    } else {
        rv = bridging_mac_event_subscribe_switch(port_info);
        when_failed_trace(rv, exit, ERROR, "Failed to subscribe to Switch");
    }

exit:
    return rv;
}

static int dm_bridging_mac_event_unsubscribe(port_info_t* port_info) {
    int rv = -1;

    when_null(port_info, exit);

    rv = amxb_subscription_delete(&port_info->mac_subscription);

exit:
    return rv;
}

void dm_bridging_mac_event_port_up(UNUSED const char* sig,
                                   const amxc_var_t* data,
                                   void* priv) {
    port_info_t* port_info = (port_info_t*) priv;
    bool isup = amxc_var_dyncast(bool, data);

    when_null(port_info, exit);

    SAH_TRACEZ_INFO(ME, "Port %s is %s", amxd_object_get_name(port_info->port_obj, AMXD_OBJECT_NAMED),
                    isup ? "up" : "down");
    if(isup) {
        dm_bridging_mac_event_subscribe(port_info);
        // Only subscribe once and stay subscribed when port goes down (won't have an effect)
        netmodel_closeQuery(port_info->query_up);
        port_info->query_up = NULL;
    }

exit:
    return;
}

int dm_bridging_mac_event_setup(port_info_t* port_info) {
    int rv = -1;
    const char* lowerlayers = NULL;

    when_null(port_info, exit);

    lowerlayers = GET_CHAR(amxd_object_get_param_value(port_info->port_obj, "LowerLayers"), NULL);
    when_str_empty_trace(lowerlayers, exit, ERROR, "LowerLayers of %s is NULL",
                         amxd_object_get_name(port_info->port_obj, AMXD_OBJECT_NAMED));

    SAH_TRACEZ_INFO(ME, "Open isUp query for %s", lowerlayers);
    port_info->query_up = netmodel_openQuery_isUp(lowerlayers,
                                                  "bridging-manager",
                                                  "",
                                                  netmodel_traverse_down,
                                                  dm_bridging_mac_event_port_up,
                                                  port_info);
    when_null_trace(port_info->query_up, exit, ERROR, "Failed to create isUp query");

    rv = 0;
exit:
    return rv;
}

int dm_bridging_mac_event_cleanup(port_info_t* port_info) {
    int rv = -1;

    when_null(port_info, exit);

    dm_bridging_mac_event_unsubscribe(port_info);
    netmodel_closeQuery(port_info->query_up);
    port_info->query_up = NULL;

    rv = 0;
exit:
    return rv;
}

amxd_status_t _Port_GetMACList(amxd_object_t* object,
                               UNUSED amxd_function_t* func,
                               amxc_var_t* args,
                               UNUSED amxc_var_t* ret) {
    port_info_t* port_info = (port_info_t*) object->priv;
    amxc_var_t* mac_list = amxc_var_add_key(amxc_llist_t, args, "mac_list", NULL);
    amxc_var_t local_ret;
    amxc_string_t mac_object;
    char* sub_obj = NULL;

    amxc_var_init(&local_ret);
    amxc_string_init(&mac_object, 0);

    when_null_trace(port_info, exit, INFO, "Missing private data");
    when_null_trace(port_info->mac_subscription, exit, INFO, "Missing subscription");

    sub_obj = amxb_subscription_get_object(port_info->mac_subscription);
    when_null_trace(sub_obj, exit, ERROR, "Missing subscription object");

    amxc_string_setf(&mac_object, "%s.", sub_obj);
    SAH_TRACEZ_INFO(ME, "Get %s", amxc_string_get(&mac_object, 0));
    amxb_get(amxb_be_who_has(amxc_string_get(&mac_object, 0)), amxc_string_get(&mac_object, 0), -1,
             &local_ret, 5);

    amxc_var_for_each(result, GETI_ARG(&local_ret, 0)) {
        const char* mac = GET_CHAR(result, "MACAddress");
        if((mac != NULL) && (*mac != 0)) {
            amxc_var_add(cstring_t, mac_list, mac);
        }
    }

exit:
    amxc_var_clean(&local_ret);
    amxc_string_clean(&mac_object);
    return amxd_status_ok;
}
