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
                }
{% if (BDfn.isInterfaceWireless(Port.Alias)) : %}
                    parameter IsWireless = true;
                    parameter WirelessSectionName = "{{Port.Alias}}";
{% endif %}
{% endfor %}
            }
        }
    }
}
