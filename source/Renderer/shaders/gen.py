# compiles the vulkan shaders into spir-v C arrays (vk/spv/*.spv.inc) with librw's gen.py
# usage: python gen.py [path to glslangValidator]
import os, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
rwshaders = os.path.join(here, "..", "..", "..", "third-party", "librw", "src", "vk", "shaders")
glslang = sys.argv[1] if len(sys.argv) > 1 else r"C:\VulkanSDK\1.4.363.1\Bin\glslangValidator.exe"
FULLLIGHT = ["-DDIRECTIONALS", "-DPOINTLIGHTS", "-DSPOTLIGHTS"]

vk = [
	# librw's own
	("im2d_vert", os.path.join(rwshaders, "im2d.vert"), []),
	("im3d_vert", os.path.join(rwshaders, "im3d.vert"), []),
	# the sky, the water, the soft particles and the shadows' blur
	("shadowblur_frag", "shadowblur.frag", []),
	("sky_frag", "sky.frag", []),
	("skyatmo_vert", "skyatmo.vert", []),
	("skyatmo_frag", "skyatmo.frag", []),
	("water_frag", "water.frag", []),
	("softparticle_vert", "softparticle.vert", []),
	("softparticle_frag", "softparticle.frag", []),
	# the water's ray traced reflections, with ray queries
	("water_rt_vert", "water.vert", []),
	("water_rt_frag", "water.frag", ["-DRT"]),
	# the custom pipelines
	("pipe_vert", "pipe.vert", []),
	("pipe_fullLight_vert", "pipe.vert", FULLLIGHT),
	("pipe_wind_vert", "pipe.vert", ["-DWIND"]),
	("pipe_wind_fullLight_vert", "pipe.vert", FULLLIGHT + ["-DWIND"]),
	# the cars' curved triangles near the camera, with the tessellation setting
	("pipe_tesc", "pipe.tesc", []),
	("pipe_tese", "pipe.tese", []),
	("pipe_frag", "pipe.frag", []),
	("pipe_noAT_frag", "pipe.frag", ["-DNO_ALPHATEST"]),
	("pipe_stochastic_frag", "pipe.frag", ["-DSTOCHASTIC"]),
	("pipe_stochastic_noAT_frag", "pipe.frag", ["-DSTOCHASTIC", "-DNO_ALPHATEST"]),
	# the screen space reflections, apart: their march would weigh on every other draw
	("pipe_ssr_frag", "pipe.frag", ["-DSSR"]),
	("pipe_ssr_noAT_frag", "pipe.frag", ["-DSSR", "-DNO_ALPHATEST"]),
	("pipe_ssr_stochastic_frag", "pipe.frag", ["-DSSR", "-DSTOCHASTIC"]),
	("pipe_ssr_stochastic_noAT_frag", "pipe.frag", ["-DSSR", "-DSTOCHASTIC", "-DNO_ALPHATEST"]),
	# the ray traced reflections, with ray queries
	("pipe_rt_frag", "pipe.frag", ["-DRT"]),
	("pipe_rt_noAT_frag", "pipe.frag", ["-DRT", "-DNO_ALPHATEST"]),
	("pipe_rt_stochastic_frag", "pipe.frag", ["-DRT", "-DSTOCHASTIC"]),
	("pipe_rt_stochastic_noAT_frag", "pipe.frag", ["-DRT", "-DSTOCHASTIC", "-DNO_ALPHATEST"]),
	# the opaque buildings batched, with multi draw indirect
	("pipe_batch_vert", "pipe_batch.vert", []),
	("pipe_batch_noAT_frag", "pipe_batch.frag", ["-DNO_ALPHATEST"]),
	# the same into the culling's depth
	("pipe_batch_depth_vert", "pipe_batch.vert", ["-DDEPTH"]),
	("pipe_batch_depth_frag", "pipe_batch_depth.frag", []),
	# the vehicles batched, the blended ones test the alpha
	("pipe_batch_car_vert", "pipe_batch.vert", ["-DCAR"]),
	("pipe_batch_car_frag", "pipe_batch.frag", ["-DCAR"]),
	("pipe_batch_car_noAT_frag", "pipe_batch.frag", ["-DCAR", "-DNO_ALPHATEST"]),
	# the gpu culled buildings and objects, with draw indirect count
	("gpuscene_comp", "gpuscene.comp", []),
	# the imgui overlay
	("overlay_vert", "overlay.vert", []),
	("overlay_frag", "overlay.frag", []),
]

# the curved triangles', lit by pixel
vk += [("pipe_pixel" + name[4:], src, defs + ["-DPIXEL_LIGHT"] + FULLLIGHT) for name, src, defs in vk if src == "pipe.frag"]

for name, src, defs in vk:
	out = os.path.join(here, "vk", "spv", name + ".spv.inc")
	# an absolute src stays as it is
	src = os.path.join(here, "vk", src)
	subprocess.run([sys.executable, os.path.join(rwshaders, "gen.py"), glslang, "-o", out, "-n", name, src] + defs, check=True)
