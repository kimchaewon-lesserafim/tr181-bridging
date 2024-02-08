%populate {
    object Bridging.Bridge {
{% for (let Bridge in BD.Bridges ) : %}
        instance add ("{{ lc(Bridge) }}") {
            parameter Enable = true;
            object Port {
                instance add("{{ lc(Bridge) }}_bridge") {
                    parameter ManagementPort = true;
                    parameter Enable = true;
                    parameter Name = "{{BD.Bridges[Bridge].Name}}";
                }
{% for (let Port in BD.Bridges[Bridge].Ports ) : %}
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
{% elif (BDfn.isInterfaceMoca(Port.Name)) : %}
{% IntfIndex = BDfn.getInterfaceIndex(Port.Name, "moca");
if (IntfIndex >= 0 ) : %}
                    parameter LowerLayers = "Device.Moca.Interface.{{IntfIndex+1}}.";
{% endif %}
{% else %}
{% IntfIndex = BDfn.getInterfaceIndex(Port.Name, "ethernet");
if (IntfIndex >= 0 ) : %}
                    parameter LowerLayers = "Device.Ethernet.Interface.{{IntfIndex+1}}.";
{% endif;%}
{% endif %}
                }
{% endfor %}
            }
        }
{% endfor %}
    }
}
