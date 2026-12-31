# Non-Euclidean 3D OpenGL Engine — Architecture & Geometry Notes

## 1. Engine Feasibility & Workflow with Claude
- **Best Approach:** Use **Claude Code** or a local editor workflow rather than pasting from chat. Build in strict layers:
  1. Minimal C++/Rust/WebGL template (GLFW + GLM) rendering basic geometry.
  2. Isolated lighting pass (Blinn-Phong/PBR + shadows) before adding non-Euclidean distortions.
  3. Non-Euclidean math & projection layer.
- **Key Bottlenecks:**
  - Combining lighting/shadows with curved space (standard `1/d²` falloff and Euclidean light vectors break).
  - Mesh tessellation (triangles rasterize linearly in screen space, so large triangles bend weirdly in curved space unless subdivided).
  - OpenGL framebuffer/state bugs across multi-pass rendering.

## 2. Hyperbolic Space ($\mathbb{H}^3$) Architecture
- **Coordinate Model:** Hyperboloid (Minkowski) model in $\mathbb{R}^{3,1}$, where $x^2 + y^2 + z^2 - w^2 = -1$ ($w > 0$).
- **Transforms:** Isometries (translations/rotations) are standard `4x4` Lorentz matrices ($SO^+(3,1)$)—native `mat4` and `vec4` work directly. Re-normalize drift every frame using the Minkowski inner product.
- **Screen Projection:** Project hyperboloid coordinates into the **Klein** (divide $x, y, z$ by $w$) or **Poincaré** model in the vertex shader before applying perspective projection.
- **Hyperbolic Lighting:**
  - Geodesic distance: $d = \operatorname{acosh}(-\langle P, L \rangle)$
  - Light attenuation: $1 / \sinh^2(d)$ (since sphere surface area grows as $\sinh^2(r)$)
  - Tangent vector toward light $L$ at point $P$: $T = L + \langle P, L \rangle P$ (normalized under the Minkowski metric).

## 3. Existing Open-Source Reference Projects
- **HyperEngine / Hyperbolica (CodeParade):** `4x4` Lorentz matrices + Klein projection + mesh subdivision (`https://github.com`).
- **HyperRogue (Zeno Rogue):** Open-source C++/OpenGL engine supporting $\mathbb{H}^3$, $\mathbb{S}^3$, $\mathbb{H}^2 \times \mathbb{R}$, and Nil (`https://github.com`).
- **Curved Spaces (Jeff Weeks):** C/OpenGL 3-manifold simulator and projection math papers (`geometrygames.org/CurvedSpaces`).
- **Shadertoy Geodesic Raymarchers:** Exact curved ray stepping ($P(\tau) = \cosh(\tau)P_0 + \sinh(\tau)V$) for effortless shadows and reflections.

## 4. Uncharted Geometries Worth Exploring
- **Sol Geometry (Thurston):** $ds^2 = e^{2z}dx^2 + e^{-2z}dy^2 + dz^2$. Exponential stretching/shrinking along perpendicular axes creates surreal anamorphic corridors.
- **$\widetilde{SL_2(\mathbb{R})}$:** Twisted fiber bundle over $\mathbb{H}^2$; light rays spiral upward like a corkscrew.
- **Variable-Curvature Spaces (General Relativity):** Dynamic local scalar curvature / metric tensor $g_{ij}(x)$ integrated via RK4 geodesic raymarching ($\ddot{x}^k + \Gamma^k_{ij}\dot{x}^i\dot{x}^j = 0$) in GLSL.
- **Finsler / Randers Geometry:** Asymmetric, direction-dependent distance ($d(A, B) \neq d(B, A)$); space compresses when looking one way and stretches when looking back.
- **$L_1$ (Taxicab) / $L_\infty$ (Chebyshev) Metrics:** Non-rotational norms causing cubist shearing when turning the camera.
- **Sub-Riemannian (Carnot-Carathéodory) Geometry:** Movement/light constrained to local planes, producing spiral geodesics.

---

## 5. Review Notes & Corrections (2026-12-31)

### What checks out
- Hyperboloid model + Lorentz `mat4` isometries + Klein projection is the standard, correct pipeline.
- $d = \operatorname{acosh}(-\langle P, L\rangle)$, $1/\sinh^2(d)$ attenuation, and $T = L + \langle P,L\rangle P$ are all correct ($\langle T,P\rangle = 0$, $|T| = \sinh d$, so $T/\sinh d$ is the unit geodesic direction).
- Geodesic $\cosh(\tau)P_0 + \sinh(\tau)V$ and the Sol metric are correct.

### Corrections
1. **Tessellation is mostly a non-issue for $\mathbb{H}^3$ + Klein.** Geodesics are straight lines and totally geodesic planes are flat in Klein; Klein + pinhole camera is a projective map, so geodesic triangles rasterize *exactly*. You can put Lorentz coords straight into clip space and let the GPU's `w`-divide do it. Subdivision matters only for intentionally curved meshes, per-vertex lighting quality, $\mathbb{S}^3$, and non-projective models (Poincaré, Nil, Sol).
2. **"Klein *or* Poincaré" is misleading.** Vertex screen positions agree (rays from the camera are radial in both), but Poincaré edges are circular arcs, so linear rasterization is wrong. Use Klein for rendering.
3. **Drift correction belongs on the matrix:** Gram–Schmidt the camera matrix columns under the Minkowski inner product, not just the points.
4. **Use the Minkowski dot everywhere in shading.** Normals, view and light vectors must be tangent vectors at $P$; a stray Euclidean `dot()` in Blinn-Phong is the classic bug. Clamp the `acosh` argument to $\ge 1$.
5. **$L_1$/$L_\infty$ "cubist shearing" is dubious.** Straight lines are still geodesics in those norms, so light still travels straight; differences show up in distances and in which rotations are isometries, not as shearing.
6. **"Uncharted" is overstated.** HyperRogue already renders Sol, Nil, $\widetilde{SL_2(\mathbb{R})}$; *Ray-marching Thurston Geometries* (Coulon, Matsumoto, Segerman, Trettel) covers all eight. Variable-curvature raytracing is essentially GR / black-hole rendering (and GR uses a Lorentzian spacetime metric, not a spatial one). Finsler/Randers and sub-Riemannian are the genuinely fresh ones — though in the sub-Riemannian limit the visual sphere collapses to a circle, so "what is an image" is itself an open question.

### Missing items
- **Float precision far from origin:** coordinates grow like $e^d$; at $d \approx 15$, $\cosh d \approx 10^6$ and float32 jitters. Keep the camera at the origin and move the world (recentering), and cull distant objects. Practically more important than the listed bottlenecks.
- **Build order:** do the hyperbolic camera/transforms with unlit geometry *before* lighting (Euclidean lighting gets rewritten anyway). A regular honeycomb such as $\{4,3,5\}$ is a great first test scene.
- **$\mathbb{S}^3$** is the easier sibling, with its own catch: geometry with $w < 0$ appears behind the camera → two passes.
- **Shadows are easier than implied:** move the light to the origin via an isometry and Klein-project from there; standard shadow cube maps work because the map is projective.

### Small fixes
- All links are bare `https://github.com`. Real repos: `zenorogue/hyperrogue`; Jeff Weeks' Curved Spaces is open source.
- Hyperbolica is a closed-source Unity game; existence of a "HyperEngine" repo is unverified.
- GLFW + GLM are C++ tooling, not WebGL — pick one stack.
- "Effortless shadows" via raymarching oversells it: you still need SDFs valid in curved space and a lot of GPU time.

### Link to this repo
A **hyperbolic turtle**: L-system trees in $\mathbb{H}^2$/$\mathbb{H}^3$ can branch forever without overlapping, since space grows exponentially. A small first step toward the engine.

---

## 6. Candidate Novel Spaces (unusual, likely unimplemented, visually interesting)

Ordered by recommendation. "Unimplemented" is to the best of my knowledge — do a quick search before committing.

### 6.1 Rigid-body space: left-invariant metrics on $\mathbb{S}^3 = SU(2)$ ⭐
- **Geometry:** $\mathbb{S}^3$ (unit quaternions) with an anisotropic left-invariant metric given by an inertia tensor $I = \operatorname{diag}(I_1, I_2, I_3)$.
- **Key fact:** the geodesic equation is the **Euler–Arnold / free rigid-body equation**. Per ray: $\dot{\omega} = I^{-1}\big((I\omega)\times\omega\big)$ (body-frame angular velocity, 3 numbers) and $\dot{q} = \tfrac12\, q\,\omega$. Tiny GLSL.
- **Visuals:** two equal moments → Berger spheres (round $\mathbb{S}^3$ squashed along Hopf fibers: twisted, stretched space). All three distinct → the **Dzhanibekov (tennis-racket) effect** in vision: rays near the intermediate axis periodically flip, so objects in that direction appear as repeating flipped copies.
- **Why start here:** small ODE, memorable hook, and $\mathbb{S}^3$ is compact → no float-precision blowup.
- **Difficulty:** moderate.

### 6.2 Continuous family $\mathbb{H}^3 \leftrightarrow \mathbb{H}^2\times\mathbb{R} \leftrightarrow$ Sol
- **Geometry:** $ds^2 = e^{2az}dx^2 + e^{2bz}dy^2 + dz^2$. $a=b=1$: $\mathbb{H}^3$; $a=1,b=0$: $\mathbb{H}^2\times\mathbb{R}$; $a=1,b=-1$: Sol. Every intermediate value is a homogeneous space.
- **Visuals:** drag a slider and watch hyperbolic "everything recedes" morph into Sol's "stretch one way, squash the other." Individual geometries exist; a continuous explorer across the family, as far as I know, doesn't.
- **Implementation:** RK4 geodesic raymarching; only three Christoffel symbols per setting. Builds on the existing $\mathbb{H}^3$ math.
- **Difficulty:** moderate.

### 6.3 Wind space (Randers / Zermelo navigation)
- **Geometry:** light moves through a medium with velocity field $W(x)$ (a boat in a current); distances are asymmetric, $d(A,B) \ne d(B,A)$.
- **Visuals:** a constant wind only gives directional compression. A **vortex field** is far better: light spirals into whirlpools; you can see around them in one direction but not the other. The black-hole "river model" exists in physics, not as an explorable space.
- **Subtlety:** camera rays must be traced *backwards*, i.e. with the reversed metric.
- **Difficulty:** moderate; standard Zermelo ODE, wind field is just a designable function.

### 6.4 Paintable space (conformally flat / variable refractive index)
- **Geometry:** $g = n(x)^2\,\delta$. Ray equation: $\frac{d}{ds}\!\left(n\,\frac{dx}{ds}\right) = \nabla n$.
- **Visuals:** user paints $n(x)$ into a 3D texture live — lenses, mirages, light trapped in rings, animated ripples. Not novel mathematically; novel as a **sandbox / game mechanic** where shaping space is the gameplay.
- **Difficulty:** easy–moderate; most practical.

### 6.5 Cosmic-string networks (cone singularities)
- **Geometry:** flat space with lines around which the total angle is $\ne 2\pi$. Rays stay straight; crossing a hidden wedge rotates them.
- **Visuals:** doubled or missing objects, seams where the world duplicates; a network gives kaleidoscopic, crystal-like spaces.
- **Difficulty:** easy — no ray integration. Cheapest weird visuals.

### 6.6 Sub-Riemannian limit slider on Nil
- **Geometry:** Heisenberg group with vertical motion penalized by $1/\varepsilon$; $\varepsilon \to 0$ approaches the sub-Riemannian (Carnot–Carathéodory) limit.
- **Visuals:** vertical directions smear into helices; the visual field progressively collapses toward a circle. The limit is degenerate, but the *approach* is unexplored territory.

### Common implementation notes
- All fit a single Shadertoy-style fragment shader: per-pixel geodesic integration + a scene of spheres / an object lattice.
- **Shared hard part:** no closed-form SDFs in these spaces, so marching can't take big safe steps. Use conservative step bounds (see *Ray-marching Thurston Geometries*).
- **L-system tie-in:** a geodesic turtle with parallel-transported heading can grow the repo's L-system trees inside any of these spaces.
