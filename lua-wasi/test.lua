setmetatable(_G, {
  __index = function(t, name)
    -- called whenever a global is not found
    -- kotlin_resolve returns a callable if found, nil otherwise
    local fn = kotlin_resolve(name)
    if fn == nil then
      error("undefined function: " .. name, 2)
    end
    -- cache it so __index isn't called again
    t[name] = fn
    return fn
  end
})

aaaa(10, 20)