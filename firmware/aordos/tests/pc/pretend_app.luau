--@name Dice
--@color #D8432F
--@part Block 0,2,0 4,4,4 #D8432F 20,0,0
--@part Ball 0,4,0 1,0.3,1 #F5EFE1
--@part Ball 0.5,2,2 1,1,0.4 #F5EFE1 20,0,0
local app = {}
local n, pressed = 6, false
function app.input(event)
	if event.kind == "touchDown" then n = math.random(1, 6) end
end
function app.draw()
	screen.clear(Color3.fromHex("#1F4B45"))
	screen.rect(300, 110, 200, 200, Color3.fromHex("#F5EFE1"), 30)
	screen.text(tostring(n), 400, 160, Color3.fromHex("#D8432F"), "huge", "center")
	screen.text("Tap to roll", 400, 350, Color3.new(1, 1, 1), "normal", "center")
end
return app
