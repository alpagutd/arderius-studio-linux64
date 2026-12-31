  }
}

@EVENT_HANDLERS@
local event_ids = {
  OnCreate = 0, OnClose = 1, OnClick = 2, OnKeyDown = 4,
  OnFocus = 6, OnBlur = 7
}

-- Host calls this function; the form does not create a native Lua window.
function form.dispatch(sender, event_type, value)
  event_type = event_ids[event_type] or event_type
  value = value or 0
@EVENT_DISPATCH@  return false
end

return form
