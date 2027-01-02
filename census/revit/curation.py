"""Manual curation inputs for the Revit census (names as written in src/*.txt)."""

# Items judged to be duplicates, generic or my own constructed labels: removed from recall entirely.
DROP = set("""App Store|Compact Central|Selection Pre-highlight|Selected Highlight|Selection Color|Alert Color|Pre-selection Color
Properties Filter|Type Properties (Dialog)|Element Properties|Journal|Backup|Backup Folder|Local File|Sync with Central Options
Revit Home: Open|Revit Home: New|Revit Home: What's New|Dimension Types: Linear|Dimension Types: Angular|Dimension Types: Radial
Dimension Types: Diameter|Dimension Types: Arc Length|Dimension Types: Spot Elevation|Dimension Types: Spot Coordinate
Dimension Types: Spot Slope|Wheel: Zoom|Wheel: Rewind|Wheel: Pan|Wheel: Orbit|Wheel: Center|Wheel: Walk|Wheel: Look|Wheel: Up/Down|Wheel: Forward
Rewind|Wall Layer: Core Boundary|Walkthrough Frames|Walkthrough Path|Walkthrough Key Frame|Walkthrough Export|Export Walkthrough
Sheet Visibility|Viewport: Rotate|Viewport: Rotation on Sheet|Show Title|Title on Sheet|Referencing Sheet|Referencing Detail
Detail Number|Sheet Name|Sheet Issue Date|Current Revision|Approved By|Designed By|Checked By|Drawn By|Dependent Views
Scope Box (View)|Add View|New Sheet|Duplicate|Legend|Schedules|Schedule/Quantities|Plan Views|Reflected Ceiling Plan|Title Block (View)
Sun Path On|Shadows Off|Shadows On|Hide Element (Temporary)|Hide Category (Temporary)|Isolate Element|Isolate Category|Unhide Category|Unhide Element
Show Hidden|Dynamo Settings: Group Style|Dynamo Settings: Language|Dynamo Settings: Auto-Save|Dynamo Library|Script.Formula|List.Combine (Dup)
Project Browser: Views (all)|Project Browser: Legends|Project Browser: Schedules/Quantities (all)|Project Browser: Sheets (all)|Project Browser: Families|Project Browser: Groups|Project Browser: Revit Links|Project Browser: Assemblies
Room Tag|Window Tag|Door Tag|Save As: Library: Group|Save As: Library: Family|Save As: Library: View|Open Detach from Central|Open with Audit
Compact File|Save Options: Compact File|Save Options: Maximum Backups|Maximum Backups|Compact Central Model|Colors: Pre-selection|Colors: Alert|Colors: Selection
Use Hardware Acceleration|Graphics Mode: Use Hardware Acceleration|Subdivide Toposolid|Toposolid Subdivide|Simplify Surface|Elevation (Site)|Site Elevation
Create from Import: Select Import Instance|Create from Import: Specify Points File|Specify Points File|Select Import Instance
Cut Fill Report|Cut and Fill Volume|Positioning Name|Project Position|Time Zone|Latitude|Longitude|Default City List
Define Location by: Default City List|Define Location by: Internet Mapping Service|Internet Mapping Service|Weather
Framing Elevation|Place Grid Line: One Segment|Pick a Plane|Pick a Line and Use Work Plane|Cascade|Close Hidden Windows|Zoom Control|Home View
Modify Parameter|Parameter Value|Parameter Order|Parameter Tooltip|Parameter Data Type|Parameter Discipline|Family Parameters: Formula
Name (Reference)|Load into Project and Close|Rename Type (Family)|Delete Type|Text (Family)|Model Line (Family)|Reference Line (Family)
Hosted Area Load|Hosted Line Load|Load Case Nature|Rebar Style|Rebar Bar Type: Bend Diameter|Load Combinations: Usage|Shorten (Steel)|Corner Cut (Steel)|Chamfer (Steel)|Cope (Steel)
Start Extension|Moment Connection|Rebar Number|Rebar Partition|Structural Framing Tag|Structural Material Type
Flip Hand|Flip Facing|StackedItemData|ElementIntersectsBoundingBoxFilter""".replace("\n", "|").split("|"))

# Allowed family template names; every other "Family Template: ..." entry is flagged uncertain (exact file names vary by release).
FT_OK = {"Family Template: Metric Door", "Family Template: Metric Window", "Family Template: Metric Furniture",
         "Family Template: Metric Casework", "Family Template: Metric Generic Annotation",
         "Family Template: Metric Title Block", "Family Template: Metric Lighting Fixture",
         "Family Template: Metric Specialty Equipment", "Family Template: Metric Planting",
         "Family Template: Metric Entourage", "Family Template: Metric Site", "Family Template: Metric Parking",
         "Family Template: Metric Mechanical Equipment", "Family Template: Metric Electrical Equipment",
         "Family Template: Metric Plumbing Fixture", "Family Template: Metric Column",
         "Family Template: Metric Structural Column", "Family Template: Metric Structural Foundation",
         "Family Template: Generic Model", "Family Template: Metric Rebar Shape",
         "Family Template: Metric Detail Component Line Based"}

# Other names flagged uncertain (kept in recall, never turned into Register rows).
UNCERTAIN = set("""Extend to Wall Core|Terminations|Chamfer|Show Isolated Elements|Parameter Type: Image|Parameter Type: Force|Parameter Type: Common|Sizing Constraints
Steel Connection Symbols|Structural Connection Settings|Generative Design|Autodesk Rendering|Autodesk Insight|Embodied Carbon Calculator|EC3
Options: Notifications|Options: Hardware|Tab Chain Selection|Tab Key Cycle|Floating Panels|Cycle Through All|Linked Model Underlay|Halftone Link|Coordinate Sharing: Acquire
Relinquish All Mine: Borrowed|Relinquish All Mine: Worksets|Relinquish All Mine: Elements|Comment (Synchronize)|Save Local File Before Sync|Save Local File After Sync|Model Update Visualisation
Element Borrowing|Collaboration for Revit|Revit Home: Models|Revit Home: Families|Revit Home: Resources|Revit Home: Cloud Models|Revit Home: Recent Files
Editable Elements Only|Rebar Element View Visibility States|Release/Member Forces|Analytical Projection|Analytical Release|Boundary Condition Type
Wire Types|Space Type|Heating and Cooling Loads Report|Fire Protection Pre-Action|Fire Protection Other|Power Balanced|Power Unbalanced
Lining Thickness|Lining Type|Insulation Thickness|Insulation Type|MEP Fabrication Containment|Emit from Shape|Initial Color|Initial Intensity|Light Loss Factor
Autodesk Raytracer|Interactive Ray Trace|Render Appearance Library|Cloud Rendering|Rendering Settings|Exposure Control|Image Exposure
Analysis Display: Surface|Analysis Display: Markers with Text|Analysis Display: Diagram|Analysis Display Legend|Analysis Display Settings|Spatial Field
Conceptual Types|Conceptual Constructions|Building Elements Update|Mass Energy Analysis|Lighting Study|Still Sun Study|Multi-Day Study|Single Day Study|Sun Settings: Solar Study|Cast Shadows
Mass Conceptual Design|Form Element|Add Edge|Pick Path|Divided Surface Pattern|Pattern Based Curtain Panel|Rectangular Checkerboard|Triangle (Flat)|Hexagon|Rhomb|Octagon|Parallelogram|Pattern Application|Make Adaptive
Contour Line Settings|Contour Line Interval|Elevation Base|Section Graphics|Toposolid Structure|Toposolid Type|Toposolid Points|Excavate|Clip Survey Point|Northing|Easting|Specify Coordinates at Point
Mini View Object Wheel|Mini Tour Building Wheel|View Object Wheel|Tour Building Wheel|Far Clip Active|Far Clipping: No Clip|Far Clipping: Clip Without Line|Far Clipping: Clip with Line|Top Clip Plane|Bottom Clip Plane|Primary Range|Range: Base Level|Range: Top Level
User Interface: Properties|User Interface: Recent Files|User Interface: Navigation Bar|User Interface: ViewCube|Coordination Discipline|Graphic Overrides (Phase)|Phase Graphic Overrides
Display Model: Normal|Display Model: Halftone|Display Model: Do Not Display|Phase Status: Existing|Phase Status: Demolished|Phase Status: Temporary|Exclusion Option|Duplicate Option Set|Duplicate Option
Dimension Segment|Dimension Style|Text Tab Size|Show Border|Keep Readable|Spelling Dictionary|Spell Check Settings|Elevation Mark|Grid Bubble|Level Head|Level Tag
List.Deconstruct|FamilyType.Family|Edit Elevation Profile|Edit Vertical Structure|Landing Type|Calculation Rules|Multistory Top Level|Baluster Family|Rail Structure|Wrapping at Ends|Sample Height""".replace("\n", "|").split("|"))

# Recalled names judged to be the same feature as an existing Register row (manual cover decisions; counted in m).
COVERED = set("""Wall by Face|Roof by Face|Opening: Shaft|Opening: Dormer|Show Work Plane|Room Bounding|Edit Profile|Slope Arrow|Defines Roof Slope|Stair Path
Stair Tread Number|Stair Riser Number|Stair Tread/Riser Number|Curtain Panel|Corner Mullion|Join/Unjoin Roof|Beam System: Automatic|Beam System: Sketch|Beam System: 3D|Span Direction Symbol
Slab Edge|Fabric Sheet|Rebar Set Layout: Single|Bending Detail|Reinforcement Settings|Concrete Detailing|Boundary Conditions|Load Cases|Load Combinations|Analytical Automation
Structural Plan Region|Sketch Beam System|Automatic Beam System|Duct Insulation|Duct Lining|Convert to Flex Duct|Duct Pressure Loss Report|Pipe Pressure Loss Report|Pipe Insulation
Piping System|Circuit Path Mode|Switch System|Space Naming|Heating and Cooling Loads|Loss Method|MEP Fabrication Hangers|Power (Circuit)|Lighting (Circuit)|Link IFC|DWF Markup|Manage Links
Import CAD|Manage Images|Spot Elevation|Spot Slope|Ordinate Dimension|Baseline Dimension|Dimension Equality Text|Repeating Detail Component|Lines (Line Styles)|Keynoting Settings
Measure Along an Element|Review Warnings|Export Warnings|Solar Study|Display Styles|Analysis Visualization Framework|Curtain System by Face (Mass)|Floor by Face (Mass)|True North|Project North
Workset Editable|Open: All Worksets|Open with Specified Worksets|Reload Latest Version of Central|Cloud Models|Publish Model|Share View|Outdated Element|Element Borrow Request|Synchronize with Central
Show Hidden Lines|Material Takeoff|Viewport Type|Revisions on Sheet|Full Navigation Wheel|Reveal Hidden Elements|Select by ID|Select Instances|Trim/Extend Single Element|Trim/Extend Multiple Elements
Assembly Code|Customize Quick Access Toolbar|Keyboard Shortcuts Dialog|Purge Unused|Starting View|Element ID|Open IFC|Export: DWG|Export: DXF|Export: IFC|Export: PDF|Export Setup DWG/DXF|Export Setup DGN
Print Setup|Revit Viewer Mode|Update to Viewer Mode|Macro Security Settings|Application Macro Security|Document Macro Security|Void Swept Blend|Masking Region (Family)|Family Types|Schedule: Fields|Schedule: Filter
Schedule Split|Split Schedule|Note Block Schedule|Schedule Export Options|Graph Profiling|ExternalCommandData|RibbonPanel|Project Information: Project Name|Project Information: Project Number
Project Information: Project Address|Project Information: Project Status|Project Information: Author|Temporary Dimension Settings: Walls|IFC Class Mapping File|DGN Export Settings|Stair: Support (Stair by Component)
Create Energy Model|Positioning: By Shared Coordinates|Positioning: Project Base Point to Project Base Point|Convert Temporary Dimension|Open: Audit|Link CAD|Link Image|Import Image|Revisions""".replace("\n", "|").split("|"))
