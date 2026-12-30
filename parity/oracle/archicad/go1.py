import arc_gui as g
g.ensure_project()
print("lc closed", g.close_learning_center())
exec(open("probe_wall.py").read())
