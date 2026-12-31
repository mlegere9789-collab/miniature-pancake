# Observer runner for SketchUp (public Ruby API only).
# Started through SketchUp's public command-line option:  SketchUp.exe -RubyStartup run_sketchup.rb
# Environment: D8_CASES (cases.jsonl), D8_OUT (golden jsonl to write), optional D8_LIMIT, D8_ONLY (id prefix).
# Each case runs inside one operation that is aborted afterwards, so every case starts from an empty model.
# Records hold numbers, counts and flags only; the error field is the exception class name.
# STATUS: written 2026-12-30, NOT YET RUN (SketchUp could not be launched on the Observer machine).
require 'json'
require 'tmpdir'
require 'fileutils'

module D8
  CASES = ENV['D8_CASES'] or raise 'D8_CASES not set'
  OUTP  = ENV['D8_OUT'] or raise 'D8_OUT not set'
  LIMIT = (ENV['D8_LIMIT'] || '0').to_i
  ONLY  = ENV['D8_ONLY']
  TOL   = 0.001 # SketchUp's smallest edge length, recorded as data, not set

  def self.pt(a) Geom::Point3d.new(a[0].to_f, a[1].to_f, a[2].to_f) end
  def self.vec(a) Geom::Vector3d.new(a[0].to_f, a[1].to_f, a[2].to_f) end
  def self.num(x) (x.respond_to?(:nan?) && (x.nan? || x.infinite?)) ? nil : (x.is_a?(Float) ? x : x) end
  def self.faces(e) e.grep(Sketchup::Face) end
  def self.edges(e) e.grep(Sketchup::Edge) end
  def self.vol(g)
    v = g.respond_to?(:volume) ? g.volume : -1.0
    v.to_f
  end
  def self.manifold(g) g.respond_to?(:manifold?) ? g.manifold? : false end

  def self.up_face(f)
    f.reverse! if f.normal.z < 0
    f
  end

  def self.add_poly(ents, pts, hole = nil)
    f = ents.add_face(pts.map { |p| pt(p) })
    if hole
      h = ents.add_face(hole.map { |p| pt(p) })
      h.erase! if h
    end
    f
  end

  def self.mk_box(ents, dims, move = [0, 0, 0], open = false)
    x, y, z = move
    f = ents.add_face(pt([x, y, z]), pt([x + dims[0], y, z]), pt([x + dims[0], y + dims[1], z]), pt([x, y + dims[1], z]))
    f.reverse! if f.normal.z < 0
    f.pushpull(dims[2])
    if open
      top = faces(ents).max_by { |q| q.bounds.center.z }
      top.erase! if top
    end
  end

  def self.mk_prim(ents, spec)
    g = ents.add_group
    case spec['kind']
    when 'cyl'
      mv = spec['move'] || [0, 0, 0]
      circ = g.entities.add_circle(pt(mv), vec([0, 0, 1]), spec['r'], spec['segs'])
      f = g.entities.add_face(circ)
      f.reverse! if f.normal.z < 0
      f.pushpull(spec['h'])
    else
      mk_box(g.entities, spec['dims'], spec['move'] || [0, 0, 0], spec['open'])
    end
    g
  end

  def self.counts(ents)
    { 'faces' => faces(ents).size, 'edges' => edges(ents).size }
  end

  # ---------------- operations ----------------
  def self.run_case(c, model)
    a = c['args']
    ents = model.entities
    case c['op']
    when 'face_poly'
      f = add_poly(ents, a['pts'])
      o = counts(ents)
      o['area'] = faces(ents).sum { |q| q.area }
      o['faces_up'] = faces(ents).count { |q| q.normal.z > 0 }
      o['normal'] = f ? [f.normal.x, f.normal.y, f.normal.z] : nil
      o
    when 'face_multi'
      a['polys'].each { |p| (add_poly(ents, p) rescue nil) }
      o = counts(ents)
      o['area'] = faces(ents).sum { |q| q.area }
      o
    when 'lines'
      a['segs'].each { |s| ents.add_line(pt(s[0]), pt(s[1])) }
      o = counts(ents)
      before = o['faces']
      edges(ents).each { |e| e.find_faces }
      o['faces_found'] = faces(ents).size
      o['faces'] = before
      o
    when 'pushpull'
      g = ents.add_group
      f = add_poly(g.entities, a['pts'], a['hole'])
      up_face(f)
      ok = f.pushpull(a['d'])
      o = counts(g.entities)
      o['volume'] = vol(g)
      o['manifold'] = manifold(g)
      o['created'] = ok ? true : false
      o
    when 'followme', 'followme_arc', 'followme_angle', 'followme_circle'
      g = ents.add_group
      ge = g.entities
      if c['op'] == 'followme_circle'
        pc = ge.add_circle(pt([0, 0, 0]), vec([0, 1, 0]), a['profile_r'], a['profile_segs'])
        prof = ge.add_face(pc)
        path = ge.add_circle(pt([0, 0, 0]), vec([0, 0, 1]), a['radius'], a['segs'])
      else
        prof = ge.add_face((a['profile']).map { |p| pt(p) })
        if c['op'] == 'followme_arc'
          r = a['radius']
          sweep = a['sweep_deg'] * Math::PI / 180.0
          path = ge.add_arc(pt([0, r, 0]), vec([0, -1, 0]), vec([0, 0, 1]), r, 0.0, sweep, a['segs'])
        elsif c['op'] == 'followme_angle'
          t = a['turn_deg'] * Math::PI / 180.0
          l = a['len']
          pts = [pt([0, 0, 0]), pt([l, 0, 0]), pt([l + l * Math.cos(t), l * Math.sin(t), 0])]
          path = ge.add_edges(pts)
        else
          path = ge.add_edges(a['path'].map { |p| pt(p) })
        end
      end
      ok = prof.followme(path)
      o = counts(ge)
      o['volume'] = vol(g)
      o['manifold'] = manifold(g)
      o['created'] = ok ? true : false
      o
    when 'offset'
      g = ents.add_group
      f = add_poly(g.entities, a['pts'], a['hole'])
      area1 = f ? f.area : 0.0
      nf = (f.offset(a['d']) rescue nil)
      o = counts(g.entities)
      o['area'] = faces(g.entities).sum { |q| q.area }
      o['area2'] = nf ? nf.area : 0.0
      o['created'] = nf ? true : false
      o
    when 'intersect_boxes'
      mk_box(ents, a['a'], [0, 0, 0])
      mk_box(ents, a['b'], a['move'])
      ents.intersect_with(false, Geom::Transformation.new, ents, Geom::Transformation.new, true, ents.to_a)
      counts(ents)
    when 'solid_op'
      ga = mk_prim(ents, a['a'])
      gb = mk_prim(ents, a['b'])
      o = { 'vol_a' => vol(ga), 'vol_b' => vol(gb), 'solid_a' => manifold(ga), 'solid_b' => manifold(gb) }
      res = nil
      case a['op']
      when 'union'       then res = ga.union(gb)
      when 'subtract'    then res = ga.subtract(gb)
      when 'trim'        then res = ga.trim(gb)
      when 'split'       then res = ga.split(gb)
      when 'intersect'   then res = ga.intersect(gb)
      when 'outer_shell' then res = ga.outer_shell(gb)
      end
      o['result'] = res ? true : false
      grps = model.entities.grep(Sketchup::Group)
      o['groups'] = grps.size
      r = res.is_a?(Sketchup::Group) ? res : grps.last
      o['volume'] = grps.sum { |q| [vol(q), 0.0].max }
      o['faces'] = grps.sum { |q| faces(q.entities).size }
      o['manifold'] = r ? manifold(r) : false
      o
    when 'instance_transform', 'instance_transform_nonuniform'
      d = a['dims']
      if a['kind'] == 'component'
        cd = model.definitions.add('d8def')
        mk_box(cd.entities, d)
        inst = ents.add_instance(cd, Geom::Transformation.new)
      else
        inst = ents.add_group
        mk_box(inst.entities, d)
      end
      sc = a['scale']
      if sc.is_a?(Array)
        t = Geom::Transformation.scaling(ORIGIN, sc[0], sc[1], sc[2])
      else
        t = Geom::Transformation.rotation(ORIGIN, Z_AXIS, (a['rot_z'] || 0) * Math::PI / 180.0) *
            Geom::Transformation.scaling(ORIGIN, sc, sc, sc)
        t = Geom::Transformation.translation(vec(a['move'])) * t
      end
      inst.transform!(t)
      b = inst.bounds
      {
        'volume' => vol(inst), 'instances' => (a['kind'] == 'component' ? inst.definition.instances.size : 1),
        'faces' => faces(inst.definition.entities).size, 'edges' => edges(inst.definition.entities).size,
        'bbox' => [b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z]
      }
    when 'instancing'
      d = a['dims']
      if a['kind'] == 'component'
        cd = model.definitions.add('d8def')
        mk_box(cd.entities, d)
        insts = (0...a['copies']).map { |i| ents.add_instance(cd, Geom::Transformation.translation(vec([i * 3, 0, 0]))) }
        defs = model.definitions.reject { |x| x.image? || x.group? }.size
      else
        first = ents.add_group
        mk_box(first.entities, d)
        insts = [first]
        (1...a['copies']).each { |i| insts << ents.add_group.tap { |g| mk_box(g.entities, d, [i * 3, 0, 0]) } }
        defs = model.definitions.count { |x| x.group? }
      end
      insts.each { |i| i.explode } if a['explode']
      { 'instances' => model.entities.grep(Sketchup::ComponentInstance).size + model.entities.grep(Sketchup::Group).size,
        'faces' => faces(model.entities).size, 'edges' => edges(model.entities).size, 'definitions' => defs }
    when 'nested'
      inner = ents.add_group
      mk_box(inner.entities, a['dims'])
      cur = inner
      (1...a['depth']).each do |_|
        outer = ents.add_group([cur])
        outer.transform!(Geom::Transformation.scaling(ORIGIN, a['scale'], a['scale'], a['scale']))
        cur = outer
      end
      { 'volume' => vol(cur), 'instances' => model.entities.grep(Sketchup::Group).size,
        'faces' => faces(cur.entities).size, 'edges' => edges(cur.entities).size }
    when 'edge_flags'
      g = ents.add_group
      f = g.entities.add_face(ngon_pts(a['n'], 3.0))
      up_face(f)
      f.pushpull(2.0)
      es = edges(g.entities)
      es.each do |e|
        e.soft = a['soft']
        e.smooth = a['smooth']
        e.hidden = a['hidden']
      end
      { 'edges' => es.size, 'soft' => es.count(&:soft?), 'smooth' => es.count(&:smooth?),
        'hidden' => es.count(&:hidden?), 'visible' => es.count(&:visible?), 'faces' => faces(g.entities).size }
    when 'camera'
      cam = Sketchup::Camera.new(pt(a['eye']), pt(a['target']), vec(a['up']))
      cam.perspective = a['perspective']
      a['perspective'] ? (cam.fov = a['fov']) : (cam.height = a['height'])
      o = { 'dir' => v3(cam.direction), 'up' => v3(cam.up), 'xaxis' => v3(cam.xaxis), 'perspective' => cam.perspective? }
      o['fov'] = cam.fov if cam.perspective?
      o['height'] = cam.height unless cam.perspective?
      o
    when 'view_pickray'
      view = model.active_view
      cam = Sketchup::Camera.new(pt(a['eye']), pt(a['target']), vec(a['up']))
      cam.fov = a['fov']
      view.camera = cam
      w = view.vpwidth.to_f
      h = view.vpheight.to_f
      center = view.pickray(w / 2, h / 2)[1]
      left = view.pickray(0, h / 2)[1]
      top = view.pickray(w / 2, 0)[1]
      dir = cam.direction
      { 'pick_center_dot' => center.normalize.dot(dir),
        'halfangle_x' => center.angle_between(left) * 180.0 / Math::PI,
        'halfangle_y' => center.angle_between(top) * 180.0 / Math::PI }
    when 'parse_length'
      model.options['UnitsOptions']['LengthUnit'] = a['unit']
      model.options['UnitsOptions']['LengthFormat'] = 0
      v = (Sketchup.parse_length(a['s']) rescue nil)
      { 'parsed' => !v.nil?, 'inches' => v.nil? ? 0.0 : v.to_f }
    when 'format_roundtrip'
      model.options['UnitsOptions']['LengthUnit'] = a['unit']
      model.options['UnitsOptions']['LengthFormat'] = a['fmt']
      s = Sketchup.format_length(a['v'])
      back = Sketchup.parse_length(s)
      { 'roundtrip' => back.nil? ? -1.0 : back.to_f, 'str_len' => s.length }
    when 'export_counts'
      export_counts(model, a)
    when 'tol_edge'
      e = ents.add_line(pt([0, 0, 0]), pt([a['s'], 0, 0]))
      { 'created' => e ? true : false, 'edges' => edges(ents).size }
    when 'tol_face'
      f = (ents.add_face(pt([0, 0, 0]), pt([a['s'], 0, 0]), pt([0, a['s'], 0])) rescue nil)
      { 'created' => f ? true : false, 'faces' => faces(ents).size, 'edges' => edges(ents).size }
    when 'tol_gap'
      ents.add_line(pt([0, 0, 0]), pt([1, 0, 0]))
      ents.add_line(pt([1 + a['g'], 0, 0]), pt([1 + a['g'], 1, 0]))
      { 'edges' => edges(ents).size, 'vertices' => edges(ents).flat_map(&:vertices).uniq.size }
    when 'tol_t_junction'
      ents.add_line(pt([0, 0, 0]), pt([10, 0, 0]))
      ents.add_line(pt([5, a['h'], 0]), pt([5, 3, 0]))
      ents.add_line(pt([5, a['h'], 0]), pt([5, 0, 0])) rescue nil
      { 'edges' => edges(ents).size, 'vertices' => edges(ents).flat_map(&:vertices).uniq.size }
    when 'tol_large'
      s = a['s']
      f = (ents.add_face(pt([0, 0, 0]), pt([s, 0, 0]), pt([s, s, 0]), pt([0, s, 0])) rescue nil)
      { 'created' => f ? true : false, 'faces' => faces(ents).size, 'area' => f ? f.area : 0.0 }
    when 'tol_nonplanar'
      s = a['s']
      f = (ents.add_face(pt([0, 0, 0]), pt([s, 0, 0]), pt([s, s, 0]), pt([0, s, a['dz']])) rescue nil)
      { 'created' => f ? true : false, 'faces' => faces(ents).size, 'edges' => edges(ents).size }
    else
      raise 'UnknownOp'
    end
  end

  def self.v3(v) [v.x, v.y, v.z] end

  def self.ngon_pts(n, r)
    (0...n).map { |i| pt([r * Math.cos(2 * Math::PI * i / n), r * Math.sin(2 * Math::PI * i / n), 0]) }
  end

  def self.export_counts(model, a)
    ents = model.entities
    case a['shape']
    when 'prism'
      f = ents.add_face(ngon_pts(a['n'], a['r']))
      up_face(f)
      f.pushpull(a['h'])
    when 'box_with_hole'
      f = ents.add_face([pt([0, 0, 0]), pt([6, 0, 0]), pt([6, 6, 0]), pt([0, 6, 0])])
      up_face(f)
      h = ents.add_face([pt([2, 2, 0]), pt([4, 2, 0]), pt([4, 4, 0]), pt([2, 4, 0])])
      h.erase! if h
      faces(ents).first.pushpull(a['h']) rescue nil
    when 'open_box'
      mk_box(ents, [4, 4, a['h']])
      top = faces(ents).max_by { |q| q.bounds.center.z }
      top.erase! if top
    end
    dir = Dir.mktmpdir('d8x')
    out = {}
    begin
      base = File.join(dir, 'm')
      opts = { show_summary: false }
      path = case a['fmt']
             when 'obj'        then base + '.obj'
             when 'obj_tri'    then (opts[:triangulated_faces] = true; base + '.obj')
             when 'stl_ascii'  then (opts[:stl_format] = 'ascii'; base + '.stl')
             when 'stl_binary' then (opts[:stl_format] = 'binary'; base + '.stl')
             when 'dxf'        then base + '.dxf'
             end
      ok = model.export(path, opts)
      out['bytes_nonzero'] = ok && File.exist?(path) && File.size(path) > 0
      if ok && File.exist?(path)
        case a['fmt']
        when 'obj', 'obj_tri'
          t = File.read(path, mode: 'rb')
          out['obj_v'] = t.lines.count { |l| l.start_with?('v ') }
          out['obj_f'] = t.lines.count { |l| l.start_with?('f ') }
        when 'stl_ascii'
          out['stl_facets'] = File.read(path, mode: 'rb').scan(/facet normal/).size
        when 'stl_binary'
          out['stl_facets'] = File.binread(path, 4, 80).unpack('V')[0]
        when 'dxf'
          ls = File.read(path, mode: 'rb').split(/\r?\n/).map(&:strip)
          ents_l = []
          ls.each_with_index { |l, i| ents_l << ls[i + 1] if l == '0' && ls[i + 1] }
          out['dxf_3dface'] = ents_l.count('3DFACE')
          out['dxf_line'] = ents_l.count('LINE')
          out['dxf_polyline'] = ents_l.count('POLYLINE') + ents_l.count('LWPOLYLINE')
          out['dxf_total'] = out['dxf_3dface'] + out['dxf_line'] + out['dxf_polyline']
        end
      end
    ensure
      FileUtils.remove_entry(dir) rescue nil
    end
    out
  end

  def self.clean(o)
    case o
    when Hash then o.each_with_object({}) { |(k, v), h| h[k] = clean(v) }
    when Array then o.map { |x| clean(x) }
    when Float then (o.nan? || o.infinite?) ? nil : o
    else o
    end
  end

  def self.go
    build = "#{Sketchup.version}.#{Sketchup.build_number rescue 0}"
    recs = File.readlines(CASES).map { |l| JSON.parse(l) }
    recs = recs.select { |c| c['id'].start_with?(ONLY) } if ONLY && !ONLY.empty?
    recs = recs.first(LIMIT) if LIMIT > 0
    model = Sketchup.active_model
    File.open(OUTP, 'w') do |f|
      recs.each do |c|
        t0 = Time.now
        rec = { 'id' => c['id'], 'build' => build, 'tolerance' => TOL, 'ms' => 0, 'ok' => true, 'out' => {} }
        model.start_operation('d8', true)
        begin
          rec['out'] = clean(run_case(c, model))
        rescue => e
          rec['ok'] = false
          rec['error'] = e.class.name.to_s[0, 100]
        ensure
          model.abort_operation
          (model.definitions.purge_unused rescue nil)
          model.options['UnitsOptions']['LengthUnit'] = 0
          model.options['UnitsOptions']['LengthFormat'] = 0
        end
        rec['ms'] = ((Time.now - t0) * 1000).round
        f.puts(JSON.generate(rec))
        f.flush
      end
    end
  end
end

# Startup scripts run before the UI settles; wait, run, then quit.
UI.start_timer(5.0, false) do
  begin
    D8.go
  rescue => e
    File.write(D8::OUTP + '.fatal', e.class.name)
  ensure
    UI.start_timer(1.0, false) { Sketchup.quit } if ENV['D8_QUIT'] == '1'
  end
end
