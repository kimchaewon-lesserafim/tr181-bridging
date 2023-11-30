%populate {
    object Bridging.Bridge {
        instance add ("guest") {
            parameter Enable = true;
            object Port {
                instance add("guest_bridge") {
                    parameter ManagementPort = true;
                    parameter Enable = true;
                    parameter Name = "{{BD.Bridges.Guest.Name}}";
                }
{% for (let Port in BD.Bridges.Guest.Ports ) : %}
                instance add("{{Port.Alias}}") {
                    parameter Enable = true;
                    parameter Name = "{{Port.Name}}";
{% if (BDfn.isInterfaceWireless(Port.Name)) : %}
{% IntfIndex = BDfn.getInterfaceIndex(Port.Name, "wireless");
if (IntfIndex >= 0 ) : %}
                    parameter LowerLayers = "Device.WiFi.SSID.{{IntfIndex+1}}.";
{% endif %}
                    parameter IsWireless = true;
                    parameter WirelessSectionName = "{{Port.Alias}}";
{% else %}
{% IntfIndex = BDfn.getInterfaceIndex(Port.Name, "ethernet");
if (IntfIndex >= 0 ) : %}
                    parameter LowerLayers = "Device.Ethernet.Interface.{{IntfIndex+1}}.";
{% endif;%}
{% endif %}
		}
{% endfor %}
                instance add("gw-ap-backhaul"){
                    parameter ManagementPort = false;
                    parameter Enable = true;
                    parameter AcceptableFrameTypes = "AdmitOnlyVLANTagged";
                    parameter LowerLayers = "";
                    parameter Type = "CustomerVLANPort";  
                }
            }
            object VLAN {
                instance add("gw-ap-backhaul-VLAN"){
                    parameter Name = "gw-ap-backhaul";
                    parameter Enable = true;
                    parameter VLANID = 1977;
                }
            }
            object VLANPort {
                instance add("gw-ap-backhaul-VLANPort"){
                    parameter Port = "Device.Bridging.Bridge.2.Port.2.";
                    parameter Enable = true;
                    parameter Untagged = false;
                    parameter VLAN = "Device.Bridging.Bridge.2.VLAN.1.";
                }
            }
        }
    }
}
