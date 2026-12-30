import time
import arc_gui as g
from archicad import ACConnection

g.close_learning_center()
g.focus()
c = ACConnection.connect()
acc = c.commands
before = {str(e.elementId.guid) for e in acc.GetAllElements()}
g.select_tool("wall")
g.move(600, 400)
g.key("tab")
g.typ("10000")
g.key("tab")
g.typ("5000")
g.key("return")
g.move(700, 400)
g.typ("4000")
g.key("return")
g.key("escape")
print("dialogs", g.clear_dialogs())
g.select_tool("arrow")
time.sleep(2)
c = ACConnection.connect()
new = [e for e in c.commands.GetAllElements() if str(e.elementId.guid) not in before]
print(len(new), "new")
if new:
    for b in c.commands.Get2DBoundingBoxes(new):
        x = b.boundingBox2D
        print(round(x.xMin, 4), round(x.yMin, 4), round(x.xMax, 4), round(x.yMax, 4))
