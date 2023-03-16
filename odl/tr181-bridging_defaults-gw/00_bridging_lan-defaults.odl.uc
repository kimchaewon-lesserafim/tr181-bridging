%populate {
    object Bridging.Bridge {
        instance add ("lan") {
            parameter Enable = true;
            object Port {
                instance add("lan_bridge") {
                    parameter ManagementPort = true;
                    parameter Enable = true;
                    parameter Name = "{{BD.Bridges.Lan.Name}}";
                }
{% for (let Port in BD.Bridges.Lan.Ports ) : %}
                instance add("{{Port.Alias}}") {
                    parameter Enable = true;
                    parameter Name = "{{Port.Name}}";
{% if (BDfn.isInterfaceWireless(Port.Name)) : %} 
                    parameter IsWireless = true;
                    parameter WirelessSectionName = "{{Port.Alias}}";
{% else %}
{% IntfIndex = BDfn.getInterfaceIndex(Port.Name);
if (IntfIndex >= 0 ) : %}
                    parameter LowerLayers = "Device.Ethernet.Interface.{{IntfIndex+1}}.";
{% endif;%}                    
{% endif %}
                }
{% endfor %}
            }
        }
    }
}
