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

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxd/amxd_object.h>

#include <debug/sahtrace.h>

#include "bridging.h"
#include "dm_bridging.h"

#define ME "actions"

amxd_status_t _bridging_check_management_port(amxd_object_t* object,
                                              amxd_param_t* param,
                                              amxd_action_t reason,
                                              const amxc_var_t* const args,
                                              amxc_var_t* const retval,
                                              void* priv) {
    amxd_status_t status = amxd_status_unknown_error;
    amxd_object_t* ports = NULL;
    amxd_object_t* port = NULL;
    bool management_port_new;
    bool management_port_old;

    if(reason != action_param_validate) {
        status = amxd_status_invalid_action;
        goto exit;
    }

    // checks if value can be converted to parameter type.
    status = amxd_action_param_validate(object, param, reason, args, retval, priv);
    when_failed(status, exit);

    management_port_new = amxc_var_dyncast(bool, args);
    management_port_old = amxd_object_get_value(bool, object, "ManagementPort", NULL);

    // We only want to check if ManagementPort is already set if we try to set it for this port
    // and when this port isn't already the management port
    if(management_port_new && !management_port_old) {
        ports = amxd_object_findf(object, "^.");
        when_null_error(ports, "could not get port template object", exit);

        amxd_object_for_each(instance, it, ports) {
            port = amxc_llist_it_get_data(it, amxd_object_t, it);
            if(amxd_object_get_value(bool, port, "ManagementPort", NULL)) {
                SAH_TRACEZ_WARNING(ME, "this bridge already has a management port");
                status = amxd_status_invalid_value;
                goto exit;
            }
        }
    }
    SAH_TRACEZ_INFO(ME, "%s is now the management port", object->name);
    status = amxd_status_ok;

exit:
    return status;
}
