#include "vm_api.h"
#include <cstdio>
#include <cstring>
#include <string>

static void usage()
{
	std::fprintf(stderr,
		     "voice-match %s\n"
		     "  profile --input in.wav [--reference ref.json] [--user-measurement] --output profile.json\n"
		     "  plan    --input in.wav [--reference ref.json] [--user-measurement]\n"
		     "          [--depth 75 --presence 75 --control 45] --output plan.json\n"
		     "  render  --input in.wav --output out.wav [--reference ref.json] [--user-measurement]\n"
		     "          [--depth N --presence N --control N] [--report report.json]\n"
		     "  verify  --input out.wav [--reference ref.json] [--user-measurement] [--report report.json]\n"
		     "\nOutput ceiling is always -2.0 dBTP. --user-measurement selects -17.70 LUFS\n"
		     "instead of the reference JSON loudness (-17.92). It does not relax the ceiling.\n",
		     vm_version());
}

static const char *arg(int argc, char **argv, const char *key, const char *fallback = nullptr)
{
	for (int i = 0; i < argc - 1; i++)
		if (!std::strcmp(argv[i], key))
			return argv[i + 1];
	return fallback;
}
static bool has(int argc, char **argv, const char *key)
{
	for (int i = 0; i < argc; i++)
		if (!std::strcmp(argv[i], key))
			return true;
	return false;
}
static int ival(int argc, char **argv, const char *key, int def)
{
	const char *v = arg(argc, argv, key, nullptr);
	return v ? std::atoi(v) : def;
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		usage();
		return 2;
	}
	const char *cmd = argv[1];
	const char *in = arg(argc, argv, "--input");
	const char *out = arg(argc, argv, "--output");
	const char *ref = arg(argc, argv, "--reference");
	const char *report = arg(argc, argv, "--report");
	int user = has(argc, argv, "--user-measurement");
	int depth = ival(argc, argv, "--depth", 75);
	int presence = ival(argc, argv, "--presence", 75);
	int control = ival(argc, argv, "--control", 45);
	if (!std::strcmp(cmd, "profile")) {
		if (!in || !out) {
			usage();
			return 2;
		}
		int rc = vm_profile_wav(in, ref, user, out);
		return rc < 0 ? 1 : rc;
	}
	if (!std::strcmp(cmd, "plan")) {
		if (!in || !out) {
			usage();
			return 2;
		}
		int rc = vm_plan_wav(in, ref, user, depth, presence, control, out);
		return rc < 0 ? 1 : rc;
	}
	if (!std::strcmp(cmd, "render")) {
		if (!in || !out) {
			usage();
			return 2;
		}
		vm_report rep{};
		int rc = vm_render_wav(in, ref, user, depth, presence, control, out, report, &rep);
		if (rc < 0) {
			std::fprintf(stderr, "render failed (%d)\n", rc);
			return 1;
		}
		std::fprintf(stderr, "lufs %.2f  detector-tp %.2f  ffmpeg-tp %.2f  fit %s  %s\n", rep.lufs,
			     rep.true_peak_dbtp, rep.ffmpeg_true_peak_dbtp, rep.fit_name, rep.reason);
		return rep.feasible ? 0 : 3;
	}
	if (!std::strcmp(cmd, "verify")) {
		if (!in) {
			usage();
			return 2;
		}
		vm_report rep{};
		int rc = vm_verify_wav(in, ref, user, report, &rep);
		if (rc < 0)
			return 1;
		std::fprintf(stderr, "lufs %.2f  tp %.2f  ffmpeg %.2f / %.2f  %s\n", rep.lufs, rep.true_peak_dbtp,
			     rep.ffmpeg_lufs, rep.ffmpeg_true_peak_dbtp, rep.reason);
		return rep.feasible ? 0 : 3;
	}
	usage();
	return 2;
}
