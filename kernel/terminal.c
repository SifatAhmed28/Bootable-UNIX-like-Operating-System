/* kernel/terminal.c */
#include "../drivers/graphics.h"
#include "../drivers/keyboard.h"
#include "../drivers/screen.h"
#include "logo.h"

// Define content area boundaries
#define CONTENT_TOP 2
#define CONTENT_BOTTOM                                                         \
  22 // Last row for content (draw_rect height 21 from row 2 → row 22)
#define CONTENT_LEFT 1
#define CONTENT_WIDTH 78 // Cols 1–78 for green bg
#define CONTENT_BORDER_BG LIGHT_BLUE
#define CONTENT_BG GREEN

// Function to scroll the content area (keep header fixed)
void scroll_terminal() {
  // Shift rows 3–22 up to 2–21 (full row copy preserves border attributes)
  for (int row = CONTENT_TOP; row < CONTENT_BOTTOM; row++) {
    memory_copy((char *)(VIDEO_ADDRESS + get_screen_offset(0, row + 1)),
                (char *)(VIDEO_ADDRESS + get_screen_offset(0, row)),
                MAX_COLS * 2 // Full row (borders included)
    );
  }

  // Blank the last content row (22) with proper background colors
  for (int col = 0; col < MAX_COLS; col++) {
    char bg = CONTENT_BORDER_BG; // Default for borders (cols 0, 79)
    if (col >= CONTENT_LEFT && col < CONTENT_LEFT + CONTENT_WIDTH) {
      bg = CONTENT_BG; // Green for content area
    }
    unsigned char attr = COLOR(WHITE, bg);
    unsigned char *vidmem =
        (unsigned char *)(VIDEO_ADDRESS +
                          get_screen_offset(col, CONTENT_BOTTOM));
    *vidmem = ' ';        // Character: space
    *(vidmem + 1) = attr; // Attribute: white fg on bg
  }

  // Optional: Update cursor if needed, but handled in print calls
}

// Helper: string comparison
int terminal_strcmp(char *s1, char *s2) {
  int i = 0;
  while (s1[i] != 0 && s2[i] != 0) {
    if (s1[i] != s2[i])
      return 0;
    i++;
  }
  return s1[i] == s2[i];
}

// Helper: check if command starts with prefix
int str_starts_with(char *str, char *prefix) {
  int i = 0;
  while (prefix[i] != 0) {
    if (str[i] != prefix[i])
      return 0;
    i++;
  }
  return 1;
}

// Mock Filesystem
typedef struct {
  char *name;
  char *content;
} File;

File mock_files[] = {
    {"readme.txt", "Welcome to F-WAL OS!\nThis is a simple educational "
                   "OS.\nUse 'cat <filename>' to read files."},
    {"about", "F-WAL OS v1.0\nDeveloped by Zidan420."},
    {"credits", "Thanks to all open source contributors."},
    {"secret.txt", "You found the secret message!\n42 is the answer."},
    {0, 0} // Sentinel
};

// --- REFACTORED TERMINAL WITH BUFFERING ---

void terminal_print_line(char *text, int *y) {
  int x = 2;
  // Simple print that advances Y
  print_at(text, x, *y, COLOR(WHITE, GREEN));
  (*y)++;
  if (*y > CONTENT_BOTTOM - 1) {
    scroll_terminal();
    *y = CONTENT_BOTTOM - 1;
  }
}

// New cat function implementation
void cat(char *filename, int *y) {
  int found = 0;
  for (int k = 0; mock_files[k].name != 0; k++) {
    if (terminal_strcmp(filename, mock_files[k].name)) {
      found = 1;
      char *content = mock_files[k].content;
      char line_buffer[80]; // Use a fixed size buffer for line parsing
      int buffer_idx = 0;

      for (int i = 0; content[i] != 0; i++) {
        if (content[i] == '\n') {
          line_buffer[buffer_idx] = 0;
          terminal_print_line(line_buffer, y);
          buffer_idx = 0;
        } else {
          // Prevent buffer overflow
          if (buffer_idx < 78) {
            line_buffer[buffer_idx++] = content[i];
          }
        }
      }
      // Print the last line if there is any remaining content
      if (buffer_idx > 0) {
        line_buffer[buffer_idx] = 0;
        terminal_print_line(line_buffer, y);
      }
      return;
    }
  }

  if (!found) {
    terminal_print_line("File not found.", y);
  }
}

void draw_terminal() {
  draw_rect(0, 0, 80, 25, LIGHT_BLUE);
  draw_rect(0, 0, 80, 2, BLUE);
  draw_rect(1, 2, 78, 21, GREEN); // Content area

  draw_logo(30, 10);

  print_at("Terminal", 36, 1, COLOR(WHITE, BLUE));
  print_at(">>> ", 2, 3, COLOR(BLUE, GREEN));

  int x = 6;
  int y = 3;

  char command_buffer[256];
  int cmd_idx = 0;
  command_buffer[0] = 0;

  while (1) {
    char c = keyboard_read_char();
    if (!c)
      continue;

    if (c == '\b') {
      if (x > 6) { // Do not delete the prompt
        x--;
        print_char(' ', x, y, COLOR(WHITE, GREEN));
        if (cmd_idx > 0) {
          cmd_idx--;
          command_buffer[cmd_idx] = 0;
        }
      }
    }

    else if (c == '\n') {
      command_buffer[cmd_idx] = 0; // Null terminate
      y++;
      if (y > CONTENT_BOTTOM - 1) {
        scroll_terminal();
        y = CONTENT_BOTTOM - 1;
      }

      // --- COMMAND EXECUTION ---
      if (cmd_idx > 0) {
        if (terminal_strcmp(command_buffer, "help")) {
          terminal_print_line("Available commands: help, clear, cat <file>, ls",
                              &y);
        } else if (terminal_strcmp(command_buffer, "cls") ||
                   terminal_strcmp(command_buffer, "clear")) {
          // Clear screen logic: redraw everything
          draw_rect(1, 2, 78, 21, GREEN);
          y = 2; // Reset Y (will be incremented to 3 at end of loop usually?
                 // no, we set it here)
          // Actually prompt is printed at start of loop or after newline.
          // Let's just reset to top
          y = 2;
        } else if (terminal_strcmp(command_buffer, "ls")) {
          terminal_print_line("Files:", &y);
          for (int k = 0; mock_files[k].name != 0; k++) {
            terminal_print_line(mock_files[k].name, &y);
          }
        } else if (str_starts_with(command_buffer, "cat ")) {
          char *fname = command_buffer + 4; // Skip "cat "
          cat(fname, &y);
        } else {
          terminal_print_line("Unknown command.", &y);
        }
      }

      // Reset buffer
      cmd_idx = 0;
      command_buffer[0] = 0;

      // New Prompt
      if (y < 2)
        y = 2; // Safety
      x = 2;
      print_at(">>> ", x, y, COLOR(BLUE, GREEN));
      x = 6;

    }

    else {
      if (cmd_idx < 255) {
        print_char(c, x, y, COLOR(WHITE, GREEN));
        x++;
        command_buffer[cmd_idx++] = c;
        command_buffer[cmd_idx] = 0;

        if (x >= CONTENT_LEFT + CONTENT_WIDTH) {
          // Wrap text? For command input, maybe just stop or wrap.
          // Simplified: just wrap visual, but buffer continues.
          x = 2;
          y++;
          if (y > CONTENT_BOTTOM - 1) {
            scroll_terminal();
            y = CONTENT_BOTTOM - 1;
          }
        }
      }
    }
  }
}
