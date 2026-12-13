-- bridge made by @yeenrux

local ok, err = pcall(function()
    local CoreGui = game:GetService("CoreGui")
    local RunSer = game:GetService("RunService")
    local RobloxGui = CoreGui:FindFirstChild("RobloxGui")

    -- jtlyk the "YEEN" intvalue is what we watch to know when to run modules

    local old = RobloxGui:FindFirstChild("YEEN")
    if old then
        old:Destroy()
    end

    local bridge = Instance.new("IntValue")
    bridge.Name = "YEEN"
    local lv = bridge.Value

    RunSer.Heartbeat:Connect(function()
        local cv = bridge.Value

        if cv == lv then
            return
        end

        lv = cv

        pcall(function()
            require(RobloxGui.Modules.PlayerList.PlayerListManager)
        end)
    end)

    bridge.Parent = RobloxGui
    _G.__YEEN = bridge

    --print("bridge loaded")
end)

if not ok then
    warn("the bridge somehow failed to load", err)
end
