/* See LICENSE file for copyright and license details. */

/* appearance */
static const char *fontname = "monospace:size=14";
static const char *fontname_small = "monospace:size=11";

/* colors (hex format) */
static const char *col_do       = "#cc0000";  /* urgent + important: red */
static const char *col_schedule = "#ccaa00";  /* not urgent + important: yellow */
static const char *col_delegate = "#00aa00";  /* urgent + not important: green */
static const char *col_delete   = "#8b4513";  /* not urgent + not important: brown */
static const char *col_text     = "#ffffff";  /* text color: white */
static const char *col_input_bg = "#222222";  /* input field background */
static const char *col_button   = "#444444";  /* button background */

/* window dimensions */
static const unsigned int default_width  = 600;
static const unsigned int default_height = 400;

/* paths - override via EISENSHOWER_NOTES_DIR env var or -d flag */
static const char *default_notes_dir = "~/notes";

/* data file to store task assignments */
static const char *default_data_file = "~/.local/share/eisenshower/tasks.txt";

/* max tasks per quadrant */
#define MAX_TASKS 64
#define MAX_TASK_LEN 256
#define MAX_NOTES 256
