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
#include <debug/sahtrace_macros.h>

#include "bridging.h"
#include "bridging_utils.h"
#include "bridging_soc_utils.h"

#define PORT_STATUS_DOWN "down"
#define PORT_STATUS_ERROR "Error"
#define ME "bridging"

static void _netdev_link_state_cb(UNUSED const char* const sig_name,
                                  const amxc_var_t* const data,
                                  void* const priv) {
    port_info_t* port = NULL;
    const char* new_state = NULL;
    const char* old_state = NULL;

    when_null_trace(priv, exit, ERROR, "private data should contain port");
    port = (port_info_t*) priv;

    old_state = GETP_CHAR(data, "parameters.State.from");
    new_state = GETP_CHAR(data, "parameters.State.to");

    SAH_TRACEZ_INFO(ME, "trying to change %s status from %s to %s", port->port_obj->name, old_state, new_state);
    bridging_update_port_status(port, new_state);

exit:
    return;
}

static void netdev_link_get_initial_state(port_info_t* port, amxb_bus_ctx_t* ctx) {
    int rv = AMXB_ERROR_UNKNOWN;
    amxc_var_t data;
    const char* new_state = NULL;
    amxc_string_t rel_path;

    amxc_string_init(&rel_path, 0);
    amxc_var_init(&data);

    if(ctx != NULL) {
        amxc_string_setf(&rel_path, "NetDev.Link.[Name==\"%s\"].State", port->netdev_intf);
        rv = amxb_get(ctx, amxc_string_get(&rel_path, 0), 0, &data, 1);
        if(rv != AMXB_STATUS_OK) {
            SAH_TRACEZ_ERROR(ME, "NetDev link[%s] not found", port->netdev_intf);
        } else {
            new_state = GETP_CHAR(GETI_ARG(GETI_ARG(&data, 0), 0), "State");
        }
    }
    if(new_state == NULL) {
        SAH_TRACEZ_ERROR(ME, "netdev status for %s could not be found", port->netdev_intf);
        new_state = PORT_STATUS_ERROR;
    }

    bridging_update_port_status(port, new_state);
    amxc_string_clean(&rel_path);
    amxc_var_clean(&data);
}

static void netdev_link_state_subscription_new(port_info_t* port) {
    amxb_bus_ctx_t* ctx = NULL;
    amxc_string_t expr;

    amxc_string_init(&expr, 0);

    when_null_trace(port, exit, ERROR, "not a valid port");
    when_null_trace(port->netdev_intf, exit, ERROR, "not a valid netdev interface");

    ctx = amxb_be_who_has("NetDev.Link.");
    when_null_trace(ctx, exit, WARNING, "ctx not known, no subscription created");

    amxc_string_setf(&expr, "path in search_path('NetDev.Link.[Name==\"%s\"].') && "
                     "contains('parameters.State')", port->netdev_intf);
    amxb_subscription_new(&(port->netdev_status_subscription), ctx, "NetDev.Link.",
                          amxc_string_get(&expr, 0), _netdev_link_state_cb, port);
    when_null_trace(port->netdev_status_subscription, exit, WARNING, "failed to create subscription");
    netdev_link_get_initial_state(port, ctx);

exit:
    amxc_string_clean(&expr);
    return;
}

static void _netdev_new_link_added_cb(UNUSED const char* const sig_name,
                                      UNUSED const amxc_var_t* const data,
                                      void* const priv) {
    port_info_t* port = NULL;

    when_null_trace(priv, exit, ERROR, "private data should contain port");
    port = (port_info_t*) priv;

    SAH_TRACEZ_INFO(ME, "%s interface was added to NetDev", port->netdev_intf);

    if(bridge_is_enabled(port->bridge_obj)) {
        if(port->netdev_status_subscription == NULL) {
            SAH_TRACEZ_INFO(ME, "creating a new subscription on the NetDev status");
            netdev_link_state_subscription_new(port);
        } else {
            amxb_bus_ctx_t* ctx = amxb_be_who_has("NetDev.Link.");
            when_null_trace(ctx, exit, WARNING, "ctx not known, can not get initial state");
            netdev_link_get_initial_state(port, ctx);
        }
    }

exit:
    return;
}

static int _port_add_cb(UNUSED amxd_object_t* templ,
                        amxd_object_t* instance,
                        UNUSED void* priv) {
    port_info_t* port = NULL;

    when_null_trace(instance, exit, ERROR, "could not get port object");
    when_null_trace(instance->priv, exit, ERROR, "object %s has no private data", instance->name);

    port = (port_info_t*) instance->priv;
    mod_bridge_port_add(port);

exit:
    return 0;
}

static int _vlanport_add_cb(UNUSED amxd_object_t* templ,
                            amxd_object_t* instance,
                            UNUSED void* priv) {
    vlanport_info_t* vlanport = NULL;

    when_null_trace(instance, exit, ERROR, "could not get vlanport object");
    when_null_trace(instance->priv, exit, ERROR, "object %s has no private data", instance->name);

    vlanport = (vlanport_info_t*) instance->priv;
    mod_bridge_vlanport_add(vlanport);

exit:
    return 0;
}

static int _port_subscription_stop_cb(UNUSED amxd_object_t* templ,
                                      amxd_object_t* instance,
                                      UNUSED void* priv) {
    port_info_t* port = NULL;
    when_null_trace(instance, exit, ERROR, "could not get port object");
    when_null_trace(instance->priv, exit, ERROR, "object has no private data");

    port = (port_info_t*) instance->priv;
    amxb_subscription_delete(&(port->netdev_status_subscription));

    bridging_update_port_status(port, PORT_STATUS_DOWN);

exit:
    return 0;
}

static bool bridge_has_valid_mp(amxd_object_t* bridge_obj) {
    bool mp_is_valid = false;
    amxd_object_t* management_port = NULL;
    management_port = amxd_object_findf(bridge_obj, ".Port.[ManagementPort == true]");
    when_null_trace(management_port, exit, WARNING, "no management port could be found");

    mp_is_valid = amxd_object_get_value(bool, management_port, "Enable", NULL);
exit:
    return mp_is_valid;
}

static bool vlanport_config_valid(vlanport_info_t* vlanport) {
    bool config_is_valid = false;
    amxc_var_t bridge_params;
    amxc_var_t* port_params = NULL;
    amxc_var_t* vlan_params = NULL;
    amxc_var_t* vlanport_params = NULL;
    const char* bridge_standard = NULL;
    const char* port_type = NULL;
    const char* port_frame_types = NULL;
    const char* port_name = NULL;

    amxc_var_init(&bridge_params);
    amxc_var_set_type(&bridge_params, AMXC_VAR_ID_HTABLE);

    when_null_trace(vlanport, exit, ERROR, "vlanport can not be NULL");
    amxd_object_get_params(vlanport->bridge_obj, &bridge_params, amxd_dm_access_protected);
    port_params = amxc_var_add_key(amxc_htable_t, &bridge_params, "port", NULL);
    vlan_params = amxc_var_add_key(amxc_htable_t, &bridge_params, "vlan", NULL);
    vlanport_params = amxc_var_add_key(amxc_htable_t, &bridge_params, "vlanport", NULL);
    amxd_object_get_params(vlanport->port_obj, port_params, amxd_dm_access_protected);
    amxd_object_get_params(vlanport->vlan_obj, vlan_params, amxd_dm_access_protected);
    amxd_object_get_params(vlanport->vlanport_obj, vlanport_params, amxd_dm_access_protected);

    when_false_trace(GETP_BOOL(&bridge_params, "Enable"), exit, ERROR,
                     "bridge is not enable");

    bridge_standard = GETP_CHAR(&bridge_params, "Standard");
    when_str_empty_trace(bridge_standard, exit, ERROR,
                         "invalid bridge standard, can not be NULL or empty");
    when_false_trace(strcmp(bridge_standard, "802.1D-2004") != 0, exit, ERROR,
                     "invalid bridge standard, '%s' does not support vlans", bridge_standard);

    when_null_trace(vlanport->port_obj, exit, ERROR, "no port configured in vlanport");
    when_null_trace(vlanport->vlan_obj, exit, ERROR, "no vlan configured in vlanport");

    when_false_trace(GETP_BOOL(port_params, "Enable"), exit, ERROR,
                     "the port in this vlanport is not enable");
    when_false_trace(GETP_BOOL(vlan_params, "Enable"), exit, ERROR,
                     "the vlan in this vlanport is not enable");

    if(!GETP_BOOL(vlanport_params, "Untagged")) {
        port_name = GETP_CHAR(port_params, "Name");
        when_str_empty_trace(bridge_standard, exit, ERROR,
                             "invalid port name, can not be NULL or empty");

        port_type = GETP_CHAR(port_params, "Type");
        when_str_empty_trace(port_type, exit, ERROR,
                             "invalid type for %s, can not be NULL or empty", port_name);
        when_false_trace(strcmp(port_type, "CustomerVLANPort") == 0, exit, ERROR,
                         "invalid type for %s, '%s' is not a valid type for an untagged config", port_name, port_type);

        port_frame_types = GETP_CHAR(port_params, "AcceptableFrameTypes");
        when_str_empty_trace(port_frame_types, exit, ERROR,
                             "invalid port type, can not be NULL or empty");
        when_false_trace(strcmp(port_frame_types, "AdmitOnlyVLANTagged") == 0, exit, ERROR,
                         "'%s' is not a valid frame type for an untagged config", port_frame_types);

        when_false_trace(GETP_UINT32(port_params, "PVID") == GETP_UINT32(vlan_params, "VLANID"), exit, ERROR,
                         "invalid vlanport config, PVID does not match VLANID");
        config_is_valid = true;
    }

exit:
    amxc_var_clean(&bridge_params);
    return config_is_valid;
}

static void trans_add_new_port(amxd_trans_t* trans, amxc_var_t* port) {
    amxd_trans_select_pathf(trans, ".Port");
    amxd_trans_add_inst(trans, 0, GETP_CHAR(port, "Alias"));
    amxd_trans_set_cstring_t(trans, "Name", GETP_CHAR(port, "Name"));
    amxd_trans_set_bool(trans, "IsWireless", GETP_BOOL(port, "IsWireless"));
    amxd_trans_set_bool(trans, "ManagementPort", GETP_BOOL(port, "ManagementPort"));
    amxd_trans_set_bool(trans, "Enable", true);
    amxd_trans_select_pathf(trans, ".^.^");
}

static void trans_add_bridge(amxd_trans_t* trans, amxc_var_t* bridge) {
    amxd_trans_select_pathf(trans, "Bridging.Bridge.");
    amxd_trans_add_inst(trans, 0, GETP_CHAR(bridge, "Alias"));
    amxd_trans_set_bool(trans, "Enable", GETP_BOOL(bridge, "Enable"));
    amxc_var_for_each(port, GETP_ARG(bridge, "Port")) {
        trans_add_new_port(trans, port);
    }
}

/**
 * @brief Changes the bridge/port status in the datamodel
 * @param obj the object pointer
 * @param new_status char* value containing the new status
 * @return amxd_status_ok when the all actions are applied, otherwise an other error code and no changes in the data model are done.
 */
static amxd_status_t dm_bridging_update_status(amxd_object_t* obj, const char* new_status) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_trans_t trans;

    when_null_trace(obj, exit, ERROR, "object should not be NULL, can not change state");
    when_str_empty(new_status, exit);

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, obj);
    amxd_trans_set_value(cstring_t, &trans, "Status", new_status);
    rv = amxd_trans_apply(&trans, dm);

    amxd_trans_clean(&trans);

exit:
    return rv;
}

/**
 * @brief Checks if the bridge status is enabled
 * @param bridge_obj the bridge object pointer
 * @return true if the bridge status is enabled, false otherwise
 */
bool bridge_is_enabled(amxd_object_t* bridge_obj) {
    bool bridge_enabled = false;
    cstring_t current_status = NULL;

    when_null_trace(bridge_obj, exit, ERROR, "no port object given");
    current_status = amxd_object_get_value(cstring_t, bridge_obj, "Status", NULL);
    when_str_empty(current_status, exit);
    bridge_enabled = (strcmp(current_status, BRIDGE_STATUS_ENABLED) == 0);

exit:
    free(current_status);
    return bridge_enabled;
}

amxd_object_t* get_object_from_device_path(const char* device_path) {
    amxc_string_t path;
    amxd_object_t* object = NULL;
    int start_pos = -1;

    amxc_string_init(&path, 0);
    when_str_empty_trace(device_path, exit, WARNING, "could not get object, no path set");

    amxc_string_set(&path, device_path);
    start_pos = amxc_string_search(&path, ".", 0);

    when_false_trace(start_pos > 0, exit, ERROR, "failed to trim path, not a valid path");
    object = amxd_dm_findf(bridge_get_dm(), "%s", amxc_string_get(&path, start_pos + 1));
exit:
    amxc_string_clean(&path);
    return object;
}

/**
 * @brief Updates bridge status
 * @param bridge_obj the bridge object pointer
 * @param bridge_status the next bridge status enum value
 */
amxd_status_t bridging_update_bridge_status(amxd_object_t* bridge_obj, bridge_status_t bridge_status) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    const char* new_status = BRIDGE_STATUS_ERROR;

    switch(bridge_status) {
    case BRIDGE_DISABLED:
        new_status = BRIDGE_STATUS_DISABLED;
        break;
    case BRIDGE_ENABLED:
        new_status = BRIDGE_STATUS_ENABLED;
        break;
    case BRIDGE_ERROR:
        new_status = BRIDGE_STATUS_ERROR;
        break;
    default:
        new_status = BRIDGE_STATUS_DISABLED;
        break;
    }

    rv = dm_bridging_update_status(bridge_obj, new_status);
    if(rv == amxd_status_ok) {
        SAH_TRACEZ_INFO(ME, "status for bridge: %s set to %s", bridge_obj->name, new_status);
    } else {
        SAH_TRACEZ_ERROR(ME, "%s status could not be set to %s, because error %d",
                         bridge_obj->name, new_status, rv);
    }
    return rv;
}

/**
 * @brief Updates port status
 * @param port the port info structure that should be added
 * @param port_status char* value containing the next port status
 */
amxd_status_t bridging_update_port_status(port_info_t* port, const char* port_status) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    const char* new_status = NULL;

    when_null_trace(port, exit, ERROR, "port should not be NULL, can not change state");
    when_null_trace(port->port_obj, exit, ERROR, "port object should not be NULL, can not change state");
    when_str_empty(port_status, exit);

    if(strcmp(port_status, "notpresent") == 0) {
        new_status = "NotPresent";
    } else if(strcmp(port_status, "down") == 0) {
        new_status = "Down";
    } else if(strcmp(port_status, "lowerlayerdown") == 0) {
        new_status = "LowerLayerDown";
    } else if(strcmp(port_status, "dormant") == 0) {
        new_status = "Dormant";
    } else if(strcmp(port_status, "up") == 0) {
        new_status = "Up";
    } else if(strcmp(port_status, "Error") == 0) {
        new_status = "Error";
    } else {
        new_status = "Unknown";
    }

    rv = dm_bridging_update_status(port->port_obj, new_status);
    when_failed(rv, exit);

    if(amxc_ts_now(&port->last_change)) {
        SAH_TRACEZ_WARNING(ME, "could not get current time, last change will not be correct");
    }

    if(rv == amxd_status_ok) {
        SAH_TRACEZ_INFO(ME, "status for port: %s set to %s", port->port_obj->name, new_status);
    } else {
        SAH_TRACEZ_ERROR(ME, "%s status could not be set to %s, because error %d",
                         port->port_obj->name, new_status, rv);
    }
exit:
    return rv;
}

/**
 * @brief Call the bridging implemenation module to add a port to the bridge
 * @param port the port info structure that should be added
 */
void mod_bridge_port_add(port_info_t* port) {
    when_null(port, exit);
    when_false(port->port_type == VLAN_UNAWARE_PORT, exit);
    SAH_TRACEZ_INFO(ME, "adding port %s to the config", port->netdev_intf);
    if(mod_bridging_execute_port_function("add-port", port) != 0) {
        bridging_update_port_status(port, PORT_STATUS_ERROR);
        goto exit;
    }
    netdev_link_state_subscription_new(port);

exit:
    return;
}

/**
 * @brief Call the bridging implemenation module to remove a port from the bridge
 * @param port the port info structure that should be removed
 */
void mod_bridge_port_remove(port_info_t* port) {
    when_null(port, exit);
    SAH_TRACEZ_INFO(ME, "removing port %s from the config", port->netdev_intf);

    mod_bridging_execute_port_function("remove-port", port);
    amxb_subscription_delete(&(port->netdev_status_subscription));
    bridging_update_port_status(port, PORT_STATUS_DOWN);

exit:
    return;
}

/**
 * @brief Creates the new vlan interface and adds it to the bridge
 * @param vlanport The vlanport info structure that should be added
 */
void mod_bridge_vlanport_add(vlanport_info_t* vlanport) {
    when_null_trace(vlanport, exit, ERROR, "vlanport can not be NULL");
    if(vlanport_config_valid(vlanport)) {
        when_failed(mod_vlan_execute_function("create-vlan", vlanport), exit);
        mod_bridging_execute_vlanport_function("add-port", vlanport);
    }

exit:
    return;
}

/**
 * @brief Removes the vlan from the bridge and then destroys it
 * @param vlanport the vlanport info structure that should be removed
 */
void mod_bridge_vlanport_remove(vlanport_info_t* vlanport) {
    when_null_trace(vlanport, exit, ERROR, "vlanport can not be NULL");
    mod_bridging_execute_vlanport_function("remove-port", vlanport);
    mod_vlan_execute_function("destroy-vlan", vlanport);

exit:
    return;
}

/**
 * @brief Check if the bridge is configured validly, applies config accordingly
 * @param bridge_obj the bridge object pointer
 */
bridge_status_t bridge_check_and_apply_config(amxd_object_t* bridge_obj) {
    bool bridge_enabled = amxd_object_get_value(bool, bridge_obj, "Enable", NULL);
    bool was_enabled;
    bridge_status_t bridge_status = BRIDGE_ERROR;

    if(bridge_enabled) {
        if(bridge_has_valid_mp(bridge_obj)) {
            bridge_status = BRIDGE_ENABLED;
        } else {
            bridge_status = BRIDGE_ERROR;
        }
    } else {
        bridge_status = BRIDGE_DISABLED;
    }

    was_enabled = bridge_is_enabled(bridge_obj);

    switch(bridge_status) {
    case BRIDGE_ENABLED:
        if(!was_enabled) {
            mod_bridge_add_full(bridge_obj);
        }
        break;
    case BRIDGE_DISABLED:
        if(was_enabled) {
            mod_bridge_disable(bridge_obj);
        }
        break;
    case BRIDGE_ERROR:
        if(was_enabled) {
            mod_bridge_disable(bridge_obj);
        }
        break;
    }

    bridging_update_bridge_status(bridge_obj, bridge_status);
    return bridge_status;
}

/**
 * @brief Initialize a new bridge info structure
 * @param bridge pointer to bridge info structure
 */
amxd_status_t bridge_info_new(bridge_info_t** bridge) {
    amxd_status_t rv = amxd_status_invalid_function_argument;

    when_null_trace(bridge, exit, ERROR, "bridge can not be null, invalid argument");

    *bridge = (bridge_info_t*) calloc(1, sizeof(bridge_info_t));
    if(*bridge == NULL) {
        SAH_TRACEZ_ERROR(ME, "could not create new bridge_info, out of memory");
        rv = amxd_status_out_of_mem;
        goto exit;
    }
    (*bridge)->bridge_name = NULL;

    rv = amxd_status_ok;
exit:
    return rv;
}

/**
 * @brief Cleanup a bridge info structure
 * @param bridge pointer to the bridge info structure
 */
amxd_status_t bridge_info_clean(bridge_info_t** bridge) {

    if(!bridge || !(*bridge)) {
        goto exit;
    }
    free((*bridge)->bridge_name);
    free(*bridge);
    *bridge = NULL;

exit:
    return amxd_status_ok;
}

/**
 * @brief Initialize a new port info structure
 * @param port pointer to port info structure
 * @param bridge the bridge object this port is part of
 * @param netdev_intf the name of this port as used by NetDev
 */
amxd_status_t port_info_new(port_info_t** port, amxd_object_t* bridge, const char* netdev_intf) {
    amxd_status_t rv = amxd_status_invalid_function_argument;

    when_null_trace(port, exit, ERROR, "port can not be null, invalid argument");
    when_str_empty(netdev_intf, exit);

    *port = (port_info_t*) calloc(1, sizeof(port_info_t));
    if(*port == NULL) {
        SAH_TRACEZ_ERROR(ME, "could not create new port_info, out of memory");
        rv = amxd_status_out_of_mem;
        goto exit;
    }
    (*port)->bridge_obj = bridge;
    (*port)->netdev_intf = strndup(netdev_intf, 64);
    if((*port)->netdev_intf == NULL) {
        rv = amxd_status_unknown_error;
        SAH_TRACEZ_ERROR(ME, "failed to set %s as the netdev name", netdev_intf);
        goto exit;
    }
    (*port)->netdev_status_subscription = NULL;
    (*port)->netdev_new_link_subscription = NULL;
    amxc_ts_now(&(*port)->last_change);

    rv = amxd_status_ok;
exit:
    return rv;
}

/**
 * @brief Cleanup a port info structure
 * @param port pointer to the port info structure
 */
amxd_status_t port_info_clean(port_info_t** port) {

    if(!port || !(*port)) {
        goto exit;
    }

    free((*port)->netdev_intf);
    amxb_subscription_delete(&(*port)->netdev_status_subscription);
    amxb_subscription_delete(&(*port)->netdev_new_link_subscription);
    free(*port);
    *port = NULL;

exit:
    return amxd_status_ok;
}

/**
 * @brief Initialize a new port info structure
 * @param vlanport pointer to port info structure
 * @param vlanport_obj the vlanport object
 */
amxd_status_t vlanport_info_new(vlanport_info_t** vlanport, amxd_object_t* vlanport_obj) {
    amxd_status_t rv = amxd_status_invalid_function_argument;

    when_null_trace(vlanport, exit, ERROR, "vlanport can not be null, invalid argument");

    *vlanport = (vlanport_info_t*) calloc(1, sizeof(vlanport_info_t));
    if(*vlanport == NULL) {
        SAH_TRACEZ_ERROR(ME, "could not create new vlanport_info, out of memory");
        rv = amxd_status_out_of_mem;
        goto exit;
    }
    (*vlanport)->port_obj = NULL;
    (*vlanport)->bridge_obj = NULL;
    (*vlanport)->vlan_obj = NULL;
    (*vlanport)->vlanport_obj = vlanport_obj;
    (*vlanport)->vlanport_name = NULL;

    rv = amxd_status_ok;
exit:
    return rv;
}

/**
 * @brief Cleanup a vlanport info structure
 * @param vlanport pointer to the vlanport info structure
 */
amxd_status_t vlanport_info_clean(vlanport_info_t** vlanport) {

    if(!vlanport || !(*vlanport)) {
        goto exit;
    }

    free((*vlanport)->vlanport_name);
    free(*vlanport);
    *vlanport = NULL;

exit:
    return amxd_status_ok;
}

/**
 * @brief Call the bridging module to add a bridge and all of its the ports
 * @param bridge_obj the bridge object pointer
 */
void mod_bridge_add_full(amxd_object_t* bridge_obj) {
    if(mod_bridging_execute_bridge_function("add-bridge", bridge_obj) != 0) {
        bridging_update_bridge_status(bridge_obj, BRIDGE_ERROR);
        return;
    }
    amxd_object_t* port_obj = amxd_object_get_child(bridge_obj, "Port");
    amxd_object_for_all(port_obj, "[Enable == true]", _port_add_cb, NULL);
    amxd_object_t* vlanport_obj = amxd_object_get_child(bridge_obj, "VLANPort");
    amxd_object_for_all(vlanport_obj, "[Enable == true]", _vlanport_add_cb, NULL);
}

/**
 * @brief Call the bridging module to disable a bridge
 * @param bridge_obj the bridge object pointer
 */
void mod_bridge_disable(amxd_object_t* bridge_obj) {
    amxd_object_t* port_templ_obj = amxd_object_get_child(bridge_obj, "Port");
    amxd_object_for_all(port_templ_obj, "*", _port_subscription_stop_cb, NULL);

    mod_bridging_execute_bridge_function("disable-bridge", bridge_obj);
}

/**
 * @brief Call the bridging module to remove a bridge
 * @param bridge_obj the bridge object pointer
 */
void mod_bridge_remove(amxd_object_t* bridge_obj) {
    mod_bridging_execute_bridge_function("remove-bridge", bridge_obj);
}

/**
 * @brief Add the current configuration to the datamodel
 * @param config pointer to a variant structure containing the config
 */
void dm_add_config(amxc_var_t* config) {
    int rv = 0;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_trans_t trans;

    amxc_var_for_each(bridge, config) {
        const char* bridge_name = GETP_CHAR(bridge, "Alias");
        amxd_trans_init(&trans);
        amxd_object_t* bridge_obj = amxd_object_findf(amxd_dm_get_root(dm), "Bridging.Bridge.%s", bridge_name);
        if(bridge_obj) {
            SAH_TRACEZ_INFO(ME, "bridge data%s already exists", bridge_name);
            amxd_trans_select_object(&trans, bridge_obj);
            amxc_llist_t alias_paths;
            amxc_llist_t name_paths;
            amxc_var_for_each(port, GETP_ARG(bridge, "Port")) {
                amxc_llist_init(&alias_paths);
                amxc_llist_init(&name_paths);
                amxd_object_resolve_pathf(bridge_obj, &alias_paths,
                                          "^.*.Port.%s", GETP_CHAR(port, "Alias"));
                amxd_object_resolve_pathf(bridge_obj, &name_paths,
                                          "^.*.Port.[Name == '%s']", GETP_CHAR(port, "Name"));
                if(amxc_llist_is_empty(&alias_paths) && amxc_llist_is_empty(&name_paths)) {
                    amxc_llist_t vlanport_paths;
                    amxc_llist_init(&vlanport_paths);
                    amxd_object_resolve_pathf(bridge_obj, &vlanport_paths,
                                              "^.*.VLANPort.[Name == '%s']", GETP_CHAR(port, "Name"));
                    if(amxc_llist_is_empty(&vlanport_paths)) {
                        SAH_TRACEZ_INFO(ME, "new port %s, %s", GETP_CHAR(port, "Alias"), GETP_CHAR(port, "Name"));
                        trans_add_new_port(&trans, port);
                    } else {
                        SAH_TRACEZ_INFO(ME, "%s is a vlan port", GETP_CHAR(port, "Name"));
                    }
                    amxc_llist_clean(&vlanport_paths, amxc_string_list_it_free);
                } else {
                    SAH_TRACEZ_INFO(ME, "port %s already exists", GETP_CHAR(port, "Name"));
                }
                amxc_llist_clean(&alias_paths, amxc_string_list_it_free);
                amxc_llist_clean(&name_paths, amxc_string_list_it_free);

            }
        } else {
            SAH_TRACEZ_INFO(ME, "new bridge %s", bridge_name);
            trans_add_bridge(&trans, bridge);
        }
        rv = amxd_trans_apply(&trans, dm);
        if(rv != amxd_status_ok) {
            SAH_TRACEZ_WARNING(ME, "failed to apply changes for bridge %s, returned %d", bridge_name, rv);
        }

        amxd_trans_clean(&trans);
    }
}

/**
 * @brief Create a new subscription on NetDev to listen to add events for this port
 * @param port pointer to port info structure
 */
void netdev_new_link_added_subscription(port_info_t* port) {
    amxb_bus_ctx_t* ctx = NULL;
    amxc_string_t expr;

    amxc_string_init(&expr, 0);

    when_null_trace(port, exit, ERROR, "not a valid port");
    when_null_trace(port->netdev_intf, exit, ERROR, "not a valid netdev interface");

    ctx = amxb_be_who_has("NetDev.Link.");
    when_null_trace(ctx, exit, WARNING, "ctx not known, no subscription created");

    amxc_string_setf(&expr, "notification in ['dm:instance-added'] && parameters.Name == '%s'",
                     port->netdev_intf);
    amxb_subscription_new(&(port->netdev_status_subscription), ctx, "NetDev.Link.",
                          amxc_string_get(&expr, 0), _netdev_new_link_added_cb, port);
    when_null_trace(port->netdev_status_subscription, exit, WARNING, "failed to create subscription");

exit:
    amxc_string_clean(&expr);
    return;
}

/**
 * @brief Translate the port type string to enum
 * @param port pointer to port info structure
 * @param type_str char* value containing the port type from the datamodel
 */
void port_type(port_info_t* port, const char* type_str) {
    when_null_trace(port, exit, ERROR, "port can not be NULL");
    when_str_empty(type_str, exit);

    if(strcmp(type_str, "ProviderNetworkPort") == 0) {
        port->port_type = PROVIDER_NETWORK_PORT;
    } else if(strcmp(type_str, "CustomerNetworkPort") == 0) {
        port->port_type = CUSTOMER_NETWORK_PORT;
    } else if(strcmp(type_str, "CustomerEdgePort") == 0) {
        port->port_type = CUSTOMER_EDGE_PORT;
    } else if(strcmp(type_str, "CustomerVLANPort") == 0) {
        port->port_type = CUSTOMER_VLAN_PORT;
    } else if(strcmp(type_str, "VLANUnawarePort") == 0) {
        port->port_type = VLAN_UNAWARE_PORT;
    } else {
        port->port_type = UNKNOWN_PORT_TYPE;
    }

exit:
    return;
}
