%populate {
    object Bridging.Bridge {
        instance add ("lcm") {
            parameter Enable = true;
            object Port {
                instance add("lcm_bridge") {
                    parameter ManagementPort = true;
                    parameter Enable = true;
                    parameter Name = "{{BD.Bridges.Lcm.Name}}";
                }
            }
        }
    }
}
