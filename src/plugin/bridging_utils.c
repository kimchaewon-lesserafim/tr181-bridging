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
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <debug/sahtrace.h>

#include "bridging.h"
#include "bridging_utils.h"

#define ME "bridging"

amxd_status_t bridging_update_status(amxd_object_t* obj, const char* new_status) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    amxd_dm_t* dm = bridge_get_dm();
    amxd_trans_t trans;

    when_null_trace(obj, ERROR, "object should not be NULL, can not change state", exit);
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

amxd_status_t bridging_update_port_status(port_info_t* port, const char* new_status) {
    amxd_status_t rv = amxd_status_invalid_function_argument;
    const char* new_status_clean = NULL;

    when_null_trace(port, ERROR, "port should not be NULL, can not change state", exit);
    when_null_trace(port->port_obj, ERROR, "port object should not be NULL, can not change state", exit);
    when_str_empty(new_status, exit);

    if(strcmp(new_status, "notpresent") == 0) {
        new_status_clean = "NotPresent";
    } else if(strcmp(new_status, "down") == 0) {
        new_status_clean = "Down";
    } else if(strcmp(new_status, "lowerlayerdown") == 0) {
        new_status_clean = "LowerLayerDown";
    } else if(strcmp(new_status, "dormant") == 0) {
        new_status_clean = "Dormant";
    } else if(strcmp(new_status, "up") == 0) {
        new_status_clean = "Up";
    } else if(strcmp(new_status, "Error") == 0) {
        new_status_clean = "Error";
    } else {
        new_status_clean = "Unknown";
    }

    rv = bridging_update_status(port->port_obj, new_status_clean);
    when_failed(rv, exit);

    if(amxc_ts_now(&port->last_change)) {
        SAH_TRACEZ_WARNING(ME, "could not get current time, last change will not be correct");
    }

exit:
    if(rv == amxd_status_ok) {
        SAH_TRACEZ_INFO(ME, "status for %s changed to %s", port->port_obj->name, new_status_clean);
    } else if(rv == amxd_status_invalid_function_argument) {
        SAH_TRACEZ_ERROR(ME, "invalid argument in bridging_port_update_status function");
    } else {
        SAH_TRACEZ_ERROR(ME, "%s status could not be changed to %s, because error %d",
                         port->port_obj->name, new_status_clean, rv);
    }
    return rv;
}

amxd_status_t bridge_info_new(bridge_info_t** bridge) {
    amxd_status_t rv = amxd_status_invalid_function_argument;

    when_null_trace(bridge, ERROR, "bridge can not be null, invalid argument", exit);

    *bridge = (bridge_info_t*) calloc(1, sizeof(bridge_info_t));
    if(*bridge == NULL) {
        SAH_TRACEZ_ERROR(ME, "could not create new bridge_info, out of memory");
        rv = amxd_status_out_of_mem;
        goto exit;
    }

    rv = amxd_status_ok;
exit:
    return rv;
}

amxd_status_t bridge_info_clean(bridge_info_t** bridge) {

    if(!bridge || !(*bridge)) {
        goto exit;
    }

    free(*bridge);
    *bridge = NULL;

exit:
    return amxd_status_ok;
}

amxd_status_t port_info_new(port_info_t** port, amxd_object_t* bridge, const char* netdev_intf) {
    amxd_status_t rv = amxd_status_invalid_function_argument;

    if(!port) {
        SAH_TRACEZ_ERROR(ME, "port can not be null, invalid argument");
        goto exit;
    }

    if(!netdev_intf) {
        SAH_TRACEZ_ERROR(ME, "netdev interface can not be null, invalid argument");
        goto exit;
    }

    *port = (port_info_t*) calloc(1, sizeof(port_info_t));
    if(*port == NULL) {
        SAH_TRACEZ_ERROR(ME, "could not create new port_info, out of memory");
        rv = amxd_status_out_of_mem;
        goto exit;
    }
    (*port)->bridge_obj = bridge;
    (*port)->netdev_intf = strdup(netdev_intf);
    (*port)->netdev_subscription = NULL;
    amxc_ts_now(&(*port)->last_change);
    rv = amxd_status_ok;
exit:
    return rv;
}

amxd_status_t port_info_clean(port_info_t** port) {

    if(!port || !(*port)) {
        goto exit;
    }

    free((*port)->netdev_intf);
    amxb_subscription_delete(&(*port)->netdev_subscription);
    free(*port);
    *port = NULL;

exit:
    return amxd_status_ok;
}
