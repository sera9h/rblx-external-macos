-- bridge and init made by: @yeenrux

-- inspired by:
-- https://github.com/tyronetheqt/Xeno/blob/main/Xeno/include/client.lua
-- https://github.com/ChimeraLle-Real/ExternalExecutor/blob/main/ExternalExecutor/Init.lua

-- libs:
-- https://github.com/ChimeraLle-Real/Fynex

local function init()
    local CorePack = game:GetService("CorePackages")
    local CoreGui = game:GetService("CoreGui")
    local RobloxGui = CoreGui:FindFirstChild("RobloxGui")
    local HttpSer = game:GetService("HttpService")
    local UIS = game:GetService("UserInputService")

    local rGame = game
    local env = shared.__ENV or {}
    local ours = env.__ours or setmetatable({}, { __mode = "k" })
    local envs = env.__envs or setmetatable({}, { __mode = "k" })
    local renv = getfenv(0)

    local execVer = "0.6.7" -- 6767676767676767676767

    shared.__ENV = env
    env.__ours = ours
    env.__envs = envs

    local input

    pcall(function()
        input = rGame:GetService("VirtualInputManager")
    end)

    local function mark(f)
        ours[f] = debug.info(f, "s") ~= "[C]" or nil
        return f
    end


    -- bridge
    local hui = CoreGui:FindFirstChild("SeraphGui")
    if not hui then
        hui = Instance.new("Folder")
        hui.Name = "SeraphGui"
        hui.Parent = CoreGui
    end

    local bridge = RobloxGui:FindFirstChild("Seraph")
    if bridge then
        bridge:Destroy()
    end

    bridge = Instance.new("Folder")
    bridge.Name = "Seraph"
    bridge.Parent = RobloxGui

    local function createInstance(parent, class, name)
        local value = Instance.new(class)
        value.Name = name
        value.Parent = parent

        return value
    end

    local load = createInstance(bridge, "Folder", "Load")
    local loadId = createInstance(load, "IntValue", "Id")
    local loadCount = createInstance(load, "IntValue", "Count")
    local loadSource = createInstance(load, "Folder", "Source")

    local http = createInstance(bridge, "Folder", "HTTP")
    local httpId = createInstance(http, "IntValue", "Id")
    local httpCount = createInstance(http, "IntValue", "Count")
    local httpRequest = createInstance(http, "Folder", "Request")

    local bytecode = createInstance(bridge, "Folder", "Bytecode")
    local bytecodeId = createInstance(bytecode, "IntValue", "Id")
    local bytecodeScript = createInstance(bytecode, "ObjectValue", "Script")
    local bytecodeMode = createInstance(bytecode, "IntValue", "Mode")
    env.__byteid = nil

    local property = createInstance(bridge, "Folder", "Property")
    local propertyId = createInstance(property, "IntValue", "Id")
    local propertyInstance = createInstance(property, "ObjectValue", "Instance")
    local propertyName = createInstance(property, "StringValue", "Name")
    local propertyMode = createInstance(property, "IntValue", "Mode")
    env.__scriptableid = nil

    local function writer(folder, count, text)
        for _, child in folder:GetChildren() do
            child:Destroy()
        end

        local step = 180000
        local n = 0

        for i = 1, #text, step do
            n += 1
            local part = Instance.new("StringValue")
            part.Name = tostring(n)
            part.Value = string.sub(text, i, i + step - 1)
            part.Parent = folder
        end

        count.Value = n
    end


    -- getgenv
    local function getgenv()
        return env
    end


    -- encoding
    local b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    local base64Values = table.create(255)

    for i = 1, #b64 do
        base64Values[string.byte(b64, i)] = i - 1
    end

    local function base64encode(data)
        if typeof(data) == "buffer" then
            data = buffer.tostring(data)
        elseif type(data) ~= "string" then
            data = tostring(data or "")
        end

        local len = #data
        local out = table.create(math.ceil(len / 3) * 4)
        local n = 0

        for i = 1, len, 3 do
            local a = string.byte(data, i) or 0
            local b = string.byte(data, i + 1)
            local c = string.byte(data, i + 2)
            local bitmap = a * 65536 + (b or 0) * 256 + (c or 0)
            n = n + 1
            out[n] = string.sub(b64, math.floor(bitmap / 262144) % 64 + 1, math.floor(bitmap / 262144) % 64 + 1)
            n = n + 1
            out[n] = string.sub(b64, math.floor(bitmap / 4096) % 64 + 1, math.floor(bitmap / 4096) % 64 + 1)
            n = n + 1
            out[n] = b ~= nil and string.sub(b64, math.floor(bitmap / 64) % 64 + 1, math.floor(bitmap / 64) % 64 + 1) or "="
            n = n + 1
            out[n] = c ~= nil and string.sub(b64, bitmap % 64 + 1, bitmap % 64 + 1) or "="
        end

        return table.concat(out)
    end

    local function base64decode(data)
        if typeof(data) == "buffer" then
            data = buffer.tostring(data)
        else
            data = tostring(data or "")
        end

        data = string.gsub(data, "[^" .. b64 .. "=]", "")
        local len = #data
        local out = table.create(math.floor(len / 4) * 3)
        local n = 0

        for i = 1, len, 4 do
            local v1 = base64Values[string.byte(data, i) or 0]
            local v2 = base64Values[string.byte(data, i + 1) or 0]
            if v1 and v2 then
                local pad3 = string.sub(data, i + 2, i + 2) == "="
                local pad4 = string.sub(data, i + 3, i + 3) == "="
                local v3 = pad3 and 0 or (base64Values[string.byte(data, i + 2) or 0] or 0)
                local v4 = pad4 and 0 or (base64Values[string.byte(data, i + 3) or 0] or 0)
                local bitmap = v1 * 262144 + v2 * 4096 + v3 * 64 + v4
                n = n + 1
                out[n] = string.char(math.floor(bitmap / 65536) % 256)
                if not pad3 then
                    n = n + 1
                    out[n] = string.char(math.floor(bitmap / 256) % 256)
                end

                if not pad4 then
                    n = n + 1
                    out[n] = string.char(bitmap % 256)
                end
            end
        end

        return table.concat(out)
    end

    local hex = {
        encode = function(data)
            assert(typeof(data) == "string", "data must be a string")

            return (data:gsub(".", function(char)
                return string.format("%02x", char:byte())
            end))
        end,
        decode = function(data)
            assert(typeof(data) == "string", "data must be a string")
            local bytes = table.create(math.ceil(#data / 2))

            for i = 1, #data, 2 do
                local value = tonumber(data:sub(i, i + 1), 16)
                assert(value, "invalid hex")
                bytes[#bytes + 1] = string.char(value)
            end

            return table.concat(bytes)
        end,
    }
    local url = {
        encode = function(data)
            assert(typeof(data) == "string", "data must be a string")

            return HttpSer:UrlEncode(data)
        end,
        decode = function(data)
            assert(typeof(data) == "string", "data must be a string")
            data = data:gsub("+", " "):gsub("%%(%x%x)", function(hex)
                return string.char(tonumber(hex, 16))
            end)

            return (data:gsub("\r\n", "\n"))
        end,
    }

    local requesting = false
    env.__httpid = nil


    -- requests
    local function request(opts)
        if typeof(opts) ~= "table" then
            error("invalid argument #1 to 'request' (table expected)", 2)
        end

        local url = opts.Url or opts.url
        if typeof(url) ~= "string" then
            error("Must provide a URL for request", 2)
        end

        local headers = { ["User-Agent"] = "Seraph/" .. execVer }

        for k, v in opts.Headers or opts.headers or {} do
            if typeof(k) == "string" and typeof(v) == "string" and k:lower() ~= "user-agent" then
                headers[k] = v
            end
        end

        local json = HttpSer:JSONEncode({
            Url = url,
            Method = string.upper(opts.Method or opts.method or "GET"),
            Headers = headers,
            Body = opts.Body or opts.body or "",
        })

        while requesting do
            task.wait()
        end

        requesting = true
        env.__httpres = nil
        env.__httperr = nil
        local id = httpId.Value + 1
        local queued, queueError = pcall(function()
            writer(httpRequest, httpCount, json)
            httpId.Value = id
        end)

        if not queued then
            requesting = false
            error(queueError, 0)
        end

        local t0 = os.clock()

        while env.__httpid ~= id do
            if os.clock() - t0 > 35 then
                requesting = false

                return { Success = false, StatusCode = 0, StatusMessage = "timeout", Headers = {}, Body = "" }
            end

            task.wait()
        end

        requesting = false
        if env.__httperr then
            local err = tostring(env.__httperr)
            env.__httperr = nil

            return { Success = false, StatusCode = 0, StatusMessage = err, Headers = {}, Body = "" }
        end

        local res = env.__httpres
        env.__httpres = nil

        return res
    end


    -- websockets
    local sockets = {}
    env.__wsEvent = function(id, kind, data)
        local socket = sockets[id]
        if not socket then
            return
        end

        if kind == "open" then
            socket.open = true
        elseif kind == "message" then
            socket.message:Fire(data)
        elseif kind == "close" or kind == "error" then
            socket.error = data
            socket.closed = true
            socket.close:Fire()
            sockets[id] = nil
        end
    end

    local function websocketRequest(action, id, body)
        return request({
            Url = "seraph://websocket",
            Method = "POST",
            Headers = { Action = action, Id = tostring(id or 0) },
            Body = body or "",
        })
    end

    local websocket = {}
    function websocket.connect(url)
        assert(type(url) == "string", "string expected")
        local result = websocketRequest("connect", 0, url)
        local id = tonumber(result.Body)
        assert(result.Success and id and id > 0, "websocket connection failed")

        local state = { message = Instance.new("BindableEvent"), close = Instance.new("BindableEvent") }
        sockets[id] = state
        local started = os.clock()

        while not state.open and not state.closed do
            if os.clock() - started > 30 then
                sockets[id] = nil
                websocketRequest("close", id)
                error("websocket connection timed out", 2)
            end

            task.wait()
        end

        assert(state.open, state.error or "websocket connection failed")

        local out = { OnMessage = state.message.Event, OnClose = state.close.Event }
        function out:Send(data)
            assert(not state.closed, "websocket is closed")
            assert(type(data) == "string", "string expected")
            local sent = websocketRequest("send", id, base64encode(data))
            assert(sent.Success, "websocket send failed")
        end

        function out:Close()
            if state.closed then
                return
            end

            state.closed = true
            sockets[id] = nil
            websocketRequest("close", id)
            state.close:Fire()
        end

        return out
    end

    env.WebSocket = websocket
    env.websocket = websocket


    -- game http
    local function httpget(url)
        url = tostring(url)
        local ok, body = pcall(function()
            return rGame:HttpGetAsync(url)
        end)

        if ok and typeof(body) == "string" then
            return body
        end

        ok, body = pcall(function()
            return rGame:HttpGet(url)
        end)

        if ok and typeof(body) == "string" then
            return body
        end

        local response = request({ Url = url, Method = "GET" })
        if not response.Success then
            error(response.StatusMessage or "HTTP request failed", 2)
        end

        return response.Body
    end

    local proxy = {
        HttpGet = function(_, url)
            return httpget(url)
        end,
        HttpGetAsync = function(_, url)
            return httpget(url)
        end,
        HttpPost = function(_, url, body, contentType)
            assert(contentType == nil or typeof(contentType) == "string", "content type must be a string")
            local headers = contentType and { ["Content-Type"] = contentType } or nil
            local response = request({ Url = tostring(url), Method = "POST", Headers = headers, Body = body })
            if not response.Success then
                error(response.StatusMessage or "HTTP request failed", 2)
            end

            return response.Body
        end,
    }
    proxy.HttpPostAsync = proxy.HttpPost
    setmetatable(proxy, {
        __index = function(_, k)
            local v = rGame[k]
            if typeof(v) == "function" then
                return mark(function(self, ...)
                    if self == proxy then
                        return v(rGame, ...)
                    end

                    return v(self, ...)
                end)
            end

            return v
        end,
        __newindex = function(_, k, v)
            rGame[k] = v
        end,
        __tostring = function()
            return tostring(rGame)
        end,
    })

    env.request = mark(request)
    env.HttpGet = mark(httpget)
    env.http = { request = request, HttpGet = httpget }
    env.http_request = env.request


    -- loading
    local loading = false
    local loadThread
    local function loadstring(...)
        if select("#", ...) == 0 then
            error("missing argument #1 to 'loadstring' (string expected)", 2)
        end

        local src, chunk = ...
        if type(src) == "number" then
            src = tostring(src)
        elseif type(src) ~= "string" then
            error("invalid argument #1 to 'loadstring' (string expected, got " .. type(src) .. ")", 2)
        end

        if type(chunk) == "number" then
            chunk = tostring(chunk)
        elseif chunk ~= nil and type(chunk) ~= "string" then
            error("invalid argument #2 to 'loadstring' (string expected, got " .. type(chunk) .. ")", 2)
        end

        local caller = getfenv(2)
        local scriptEnv = setmetatable({}, {
            __index = function(_, name)
                local value = env[name]
                if value ~= nil then
                    return value
                end

                return caller[name]
            end,
            __newindex = caller,
        })
        envs[scriptEnv] = true
        local scriptggenv = function()
            return env
        end

        setfenv(scriptggenv, scriptEnv)
        rawset(scriptEnv, "getgenv", scriptggenv)
        if #src == 0 then
            local f = function() end
            setfenv(f, scriptEnv)

            return mark(f)
        end

        while loading do
            if loadThread and coroutine.status(loadThread) == "dead" then
                env.__loadpending = nil
                loading = false
                loadThread = nil
            else
                task.wait()
            end
        end

        loading = true
        loadThread = coroutine.running()
        local id = loadId.Value + 1
        env.__loadpending = id
        env.__loadid = nil
        env.__loadchunk = nil
        env.__loaderr = nil

        local queued, queueError = pcall(function()
            writer(loadSource, loadCount, src)
            loadId.Value = id
        end)

        if not queued then
            env.__loadpending = nil
            loading = false
            loadThread = nil

            return nil, tostring(queueError)
        end

        local t0 = os.clock()

        while env.__loadid ~= id do
            if os.clock() - t0 > 60 then
                env.__loadpending = nil
                loading = false
                loadThread = nil

                return nil, "loadstring timed out"
            end

            task.wait()
        end

        if env.__loaderr then
            local err = env.__loaderr
            env.__loaderr = nil
            env.__loadchunk = nil
            env.__loadpending = nil
            loading = false
            loadThread = nil
            if typeof(chunk) == "string" and err:sub(1, 1) == ":" then
                if chunk:sub(1, 1) == "@" then
                    err = chunk:sub(2) .. err
                else
                    err = '[string "' .. chunk .. '"]' .. err
                end
            end
 
            return nil, tostring(err)
        end

        local f = env.__loadchunk
        env.__loadchunk = nil
        env.__loadpending = nil
        loading = false
        loadThread = nil
        setfenv(f, scriptEnv)

        return mark(f)
    end


    -- script related shi
    local readingScript = false

    local function readScript(inst, hash)
        if typeof(inst) ~= "Instance" then
            error("script expected", 2)
        end

        if not (inst:IsA("LocalScript") or inst:IsA("ModuleScript") or inst:IsA("Script")) then
            error("script expected", 2)
        end

        while readingScript do
            task.wait()
        end

        readingScript = true
        env.__bytecode = nil

        local id = bytecodeId.Value + 1
        bytecodeScript.Value = inst
        bytecodeMode.Value = hash and 1 or 0
        bytecodeId.Value = id

        local start = os.clock()

        while env.__byteid ~= id do
            if os.clock() - start > 60 then
                bytecodeScript.Value = nil
                readingScript = false

                return nil
            end

            task.wait()
        end

        local bytes = env.__bytecode
        bytecodeScript.Value = nil
        readingScript = false

        return bytes
    end

    local function getscriptbytecode(inst)
        return readScript(inst, false)
    end

    local function getscripthash(inst)
        return readScript(inst, true)
    end


    -- instances
    local function descendants()
        local t = {}

        for _, v in rGame:GetDescendants() do
            table.insert(t, v)
        end

        return t
    end

    local function filterClass(names, includeCore)
        local t = {}

        for _, v in descendants() do
            if table.find(names, v.ClassName) and (includeCore or (not v:IsDescendantOf(CoreGui) and not v:IsDescendantOf(CorePack))) then
                table.insert(t, v)
            end
        end

        return t
    end

    local function scriptList()
        local modules, locals_, server = {}, {}, {}

        for _, v in descendants() do
            if not v:IsDescendantOf(CoreGui) and not v:IsDescendantOf(CorePack) then
                local class = v.ClassName
                if class == "ModuleScript" then
                    table.insert(modules, v)
                elseif class == "LocalScript" then
                    table.insert(locals_, v)
                elseif class == "Script" then
                    table.insert(server, v)
                end
            end
        end

        for _, v in locals_ do
            table.insert(modules, v)
        end

        for _, v in server do
            table.insert(modules, v)
        end

        return modules
    end


    -- compression
    local lz4compress = lz4.compress
    local lz4decompress = lz4.decompress

    -- crypto
    local function generatekey(size)
        size = size or 32
        assert(typeof(size) == "number" and size >= 0 and size % 1 == 0 and size <= 4 * 1024 * 1024, "invalid random size")
        local alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
        local bytes = table.create(size)

        for i = 1, size do
            local index = math.random(1, #alphabet)
            bytes[i] = alphabet:sub(index, index)
        end

        return base64encode(table.concat(bytes))
    end

    local function xor(data, key)
        assert(typeof(data) == "string" and typeof(key) == "string", "data and key must be strings")
        assert(#data == 0 or #key > 0, "key must not be empty")
        local bytes = table.create(#data)

        for i = 1, #data do
            local k = (i - 1) % #key + 1
            bytes[i] = string.char(bit32.bxor(data:byte(i), key:byte(k)))
        end

        return table.concat(bytes), key
    end

    local hashes = env.__hashes
    local function getHashes()
        if hashes then
            return hashes
        end

        hashes = hashLib()
        assert(typeof(hashes) == "table", "invalid HashLib")
        env.__hashes = hashes

        return hashes
    end

    local function hash(data, algo)
        assert(typeof(data) == "string", "data must be a string")
        assert(algo == nil or typeof(algo) == "string", "algorithm must be a string")

        for name, fn in pairs(getHashes()) do
            if name == algo or name:gsub("_", "-") == algo then
                return fn(data)
            end
        end
    end

    local crypt = {
        base64 = {
            encode = base64encode,
            decode = base64decode,
        },
        base64encode = base64encode,
        base64decode = base64decode,
        base64_encode = base64encode,
        base64_decode = base64decode,

        hex = hex,
        url = url,

        lz4 = {
            compress = lz4compress,
            decompress = lz4decompress,
        },
        lz4compress = lz4compress,
        lz4decompress = lz4decompress,

        generatebytes = generatekey,
        generatekey = generatekey,
        random = generatekey,
        encrypt = xor,
        decrypt = xor,
        hash = hash,
    }


    -- properties
    local checkingProperty = false
    local function scriptable(obj, name, enabled)
        while checkingProperty do
            task.wait()
        end

        checkingProperty = true
        env.__scriptable = nil
        local id = propertyId.Value + 1
        propertyInstance.Value = obj
        propertyName.Value = name
        propertyMode.Value = enabled == nil and -1 or (enabled and 1 or 0)
        propertyId.Value = id
        local start = os.clock()

        while env.__scriptableid ~= id do
            if os.clock() - start > 30 then
                propertyInstance.Value = nil
                checkingProperty = false
                return
            end

            task.wait()
        end

        local previous = env.__scriptable
        propertyInstance.Value = nil
        checkingProperty = false
        return previous
    end


    -- executor funcs
    local function identifyexecutor()
        return "Seraph", execVer
    end

    env.getgenv = mark(getgenv)
    env.identifyexecutor = mark(identifyexecutor)
    env.getexecutorname = env.identifyexecutor

    env.gethui = mark(function()
        return hui
    end)

    env.iscclosure = mark(function(f)
        assert(typeof(f) == "function", "function expected")

        return debug.info(f, "s") == "[C]"
    end)

    env.islclosure = mark(function(f)
        assert(typeof(f) == "function", "function expected")

        return debug.info(f, "s") ~= "[C]"
    end)

    env.isexecutorclosure = mark(function(f)
        if typeof(f) ~= "function" then
            error("function expected", 2)
        end

        if ours[f] then
            return true
        end

        if debug.info(f, "s") == "[C]" then
            return false
        end

        local ok, scriptEnv = pcall(getfenv, f)

        return ok and envs[scriptEnv] == true
    end)

    env.isourclosure = env.isexecutorclosure
    env.checkclosure = env.isexecutorclosure

    env.loadstring = mark(loadstring)
    env.load = env.loadstring

    env.isreadonly = mark(function(t)
        return typeof(t) == "table" and table.isfrozen(t)
    end)

    env.getinstances = mark(descendants)
    env.getscriptbytecode = mark(getscriptbytecode)
    env.getscripthash = mark(getscripthash)
    env.getscripts = mark(scriptList)
    env.getrunningscripts = env.getscripts
    env.getloadedmodules = mark(function()
        return filterClass({ "ModuleScript" }, true)
    end)

    env.isscriptable = mark(function(obj, name)
        if typeof(obj) ~= "Instance" or typeof(name) ~= "string" then
            error("instance and property name expected", 2)
        end

        return scriptable(obj, name)
    end)

    -- this is a bit fucked up and sets all instances of the class instead of just that instance
    env.setscriptable = mark(function(obj, name, enabled)
        if typeof(obj) ~= "Instance" or typeof(name) ~= "string" or typeof(enabled) ~= "boolean" then
            error("instance, property name, and boolean expected", 2)
        end

        return scriptable(obj, name, enabled)
    end)


    -- encoding and crypto
    env.base64 = { encode = base64encode, decode = base64decode }
    env.base64encode = mark(base64encode)
    env.base64decode = mark(base64decode)
    env.base64_encode = env.base64encode
    env.base64_decode = env.base64decode

    env.lz4compress = lz4compress
    env.lz4decompress = lz4decompress
    env.crypt = crypt

    pcall(function()
        local function setBase64(target)
            target.base64encode = base64encode
            target.base64decode = base64decode
            target.base64_encode = base64encode
            target.base64_decode = base64decode
            target.base64 = env.base64
        end

        setBase64(renv)
        setBase64(_G)
    end)


    -- files
    local function filePath(path)
        assert(typeof(path) == "string", "path must be a string")
        path = path:gsub("\\", "/")
        assert(path:sub(1, 1) ~= "/" and not path:find("%z"), "invalid path")
        local parts = {}

        for part in path:gmatch("[^/]+") do
            if part == ".." then
                if #parts == 0 then
                    error("invalid path", 2)
                end

                table.remove(parts)
            elseif part ~= "." then
                table.insert(parts, part)
            end
        end

        return table.concat(parts, "/")
    end

    local function fileRequest(action, path, data)
        local result = request({
            Url = "seraph://workspace",
            Method = "POST",
            Headers = { Action = action, Path = filePath(path) },
            Body = data and base64encode(data) or "",
        })
        if not result.Success then
            local messages = { -- buh
                read = "file reading failed",
                write = "file writing failed",
                append = "file appending failed",
                isfile = "file check failed",
                isfolder = "folder check failed",
                mkdir = "folder creation failed",
                delfile = "file deletion failed",
                delfolder = "folder deletion failed",
                list = "folder listing failed",
            }
            error(result.StatusMessage ~= "" and result.StatusMessage or messages[action] or "a file action failed", 3)
        end

        return result.Body
    end

    local blocked = {
-- from https://docs.sunc.io/Filesystem/
        ".exe",
        ".com",
        ".scr",
        ".pif",
        ".cpl",
        ".msc",
        ".bat",
        ".cmd",
        ".ps1",
        ".psd1",
        ".vbs",
        ".vbe",
        ".js",
        ".jse",
        ".wsf",
        ".wsh",
        ".hta",
        ".scf",
        ".lnk",
        ".zip",
        ".rar",
        ".7z",
        ".cab",
        ".iso",
        ".img",
        ".xml",
        ".msi",
        ".msp",
        ".reg",
        ".inf",
        ".url",
-- the rest of these were suggested by my friend
        ".app",
        ".dmg",
        ".pkg",
        ".mpkg",
        ".command",
        ".sh",
        ".zsh",
        ".bash",
        ".dylib",
        ".bundle",
        ".kext",
        ".workflow",
        ".scpt",
        ".scptd",
    }

    local function writable(path)
        path = filePath(path)
        if path == "" then
            error(path .. ": path is a folder", 2)
        end

        local ext = path:lower():match("(%.[^./]+)$")
        if ext and table.find(blocked, ext) then
            error("blocked extension", 2)
        end

        return path
    end

    env.readfile = mark(function(path)
        return base64decode(fileRequest("read", path))
    end)

    env.getcustomasset = mark(function(path)
        path = filePath(path)
        if path == "" then
            error("asset path must not be empty", 2)
        end

        local ext = path:match("%.([%w]+)$") or ""
        local result = request({
            Url = "seraph://asset",
            Method = "POST",
            Headers = { Extension = ext:lower(), Path = path },
        })
        if not result.Success then
            error("couldnt create asset", 2)
        end

        return result.Body
    end)

    env.writefile = mark(function(path, data)
        assert(typeof(data) == "string", "data must be a string")
        fileRequest("write", writable(path), data)
    end)

    env.appendfile = mark(function(path, data)
        assert(typeof(data) == "string", "data must be a string")
        fileRequest("append", writable(path), data)
    end)

    env.isfile = mark(function(path)
        return fileRequest("isfile", path) == "true"
    end)

    env.isfolder = mark(function(path)
        return fileRequest("isfolder", path) == "true"
    end)

    env.makefolder = mark(function(path)
        fileRequest("mkdir", path)
    end)

    env.delfile = mark(function(path)
        fileRequest("delfile", path)
    end)

    env.delfolder = mark(function(path)
        path = filePath(path)
        if path == "" then
            error("folder path must not be empty + you cannot delete the workspace folder", 2)
        end

        fileRequest("delfolder", path)
    end)

    env.listfiles = mark(function(path)
        return HttpSer:JSONDecode(fileRequest("list", path))
    end)

    env.loadfile = mark(function(path)
        return loadstring(env.readfile(path), "@" .. path)
    end)

    env.dofile = mark(function(path)
        local f, err = env.loadfile(path)
        if not f then
            error(err)
        end

        return f()
    end)


    -- inputs
    local function mouse()
        return UIS:GetMouseLocation()
    end

    local function click(btn, down)
        local p = mouse()
        input:SendMouseButtonEvent(p.X, p.Y, btn, down, rGame, 1)
    end

    env.mouse1click = mark(function()
        click(0, true)
        click(0, false)
    end)

    env.mouse1press = mark(function()
        click(0, true)
    end)

    env.mouse1release = mark(function()
        click(0, false)
    end)

    env.mouse2click = mark(function()
        click(1, true)
        click(1, false)
    end)

    env.mouse2press = mark(function()
        click(1, true)
    end)

    env.mouse2release = mark(function()
        click(1, false)
    end)

    env.mousemoveabs = mark(function(x, y)
        input:SendMouseMoveEvent(x, y, rGame)
    end)

    env.mousemoverel = mark(function(x, y)
        local p = mouse()
        input:SendMouseMoveEvent(p.X + x, p.Y + y, rGame)
    end)

    env.mousescroll = mark(function(px)
        local p = mouse()
        input:SendMouseWheelEvent(p.X, p.Y, px > 0, rGame)
    end)

    env.isrbxactive = mark(function()
        local result = request({ Url = "seraph://focus" })
        return result.Body == "true"
    end)

    env.isgameactive = env.isrbxactive


    -- other
    env.filesystem = {
        readfile = env.readfile,
        writefile = env.writefile,
        appendfile = env.appendfile,
        listfiles = env.listfiles,
        isfile = env.isfile,
        isfolder = env.isfolder,
        makefolder = env.makefolder,
        delfile = env.delfile,
        delfolder = env.delfolder,
        loadfile = env.loadfile,
        dofile = env.dofile,
    }

    env.game = proxy
    env.shared = shared

    local gameG = rawget(renv, "_G")
    if type(gameG) ~= "table" then
        gameG = _G
    end

    local gameGProxy = {}

    for k, v in pairs(gameG) do
        gameGProxy[k] = v
    end

    env._G = setmetatable(gameGProxy, {
        __index = gameG,
        __newindex = function(_, k, v)
            gameG[k] = v
            rawset(gameGProxy, k, v)
        end,
        __iter = function()
            return next, gameG, nil
        end,
    })


    -- drawing
    local drawing = drawingLib()
    env.Drawing = drawing.Drawing

    for i, v in drawing.functions do
        env[i] = v
    end
    --print("init loaded")
end

local ok, err = pcall(init)
if not ok then
    warn("init somehow failed to load", err)
end
