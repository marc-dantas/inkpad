#ifndef INKPAD_H
#define INKPAD_H

// General constants
#define DEFAULT_BGCOLOR           (Color){ 15, 15, 15, 255 }
#define PANEL_BGCOLOR             (Color){ 50, 50, 50, 130 }
#define COLOR_OPTIONS             { BLACK, WHITE, BEIGE, RED, ORANGE, YELLOW, GREEN, LIME, SKYBLUE, BLUE, PURPLE }
#define PANEL_PADDING             8          // Gap between elements inside the panel (pixels)
#define DEFAULT_THICK             8.0f       // Default thickness of stroke
#define MINIMUM_THICK             1.0f
#define MAXIMUM_THICK             (DEFAULT_THICK*5)
#define PANEL_HEIGHT              90         // Height of the panel (pixels)
#define DEFAULT_N_PAGES           1          // Default number of pages on startup
#define CANCEL_KEY                KEY_ESCAPE // Key to press to cancel action
#define DEFAULT_SMOOTH_LEASH_SIZE 4          // How long (delayed) is the pen in draw stroke mode (in pixels).
                                             // In other words, how much you have to drag the mouse to start drawing
#define MAX_SMOOTH_LEASH_SIZE     30         // Maximum smooth level to be applied
#define MAX_TEXT_SIZE             128        // Maximum text buffer size (in bytes) in Text mode

// Version
#define VERSION "0.8 DEV"
#define VERSION_NAME "Inkpad "VERSION

//// Misc ////

#define da(T) \
	T *items; \
	size_t count; \
	size_t capacity

//// Stroke ////

typedef enum {
	MODE_ERASE = 0,
	
	MODE_DRAW,
	MODE_LINE,
	MODE_RECT,
	MODE_TEXT,
	MODE_CIRCLE,
} Mode;

typedef struct {
	float thick;
	Color color;
	int   smoothness; // value in pixels of the radius of smooth leash
} Stroke;

//// History ////

typedef enum {
	ACTION_ADD_ENTITY = 0,
	ACTION_REMOVE_ENTITY,
	ACTION_CLEAR
} ActionKind;

typedef struct {
	ActionKind kind;
	union {
		size_t canvas_start;
		size_t entity_index;
	};
} Action;

typedef struct {
	da(Action);
	size_t top;
} History;

//// Entities ////

typedef enum {
	ENTITY_PATH = 0,
	ENTITY_LINE,
	ENTITY_RECT,
	ENTITY_CIRCLE,
	ENTITY_TEXT
} EntityKind;

typedef struct {
	da(Vector2);
} EntityPath;

typedef struct {
	Vector2 start, end;
} EntityLine;

typedef struct {
	Rectangle bb;
} EntityRect;

typedef struct {
	Vector2 center;
	size_t radius;
} EntityCircle;

typedef struct {
	Vector2 position;
	char content[MAX_TEXT_SIZE];
} EntityText;

typedef struct {
	EntityKind kind;
	Stroke     stroke;
	Rectangle  bb;
	union {
		EntityPath path;
		EntityLine line;
		EntityRect rect;
		EntityCircle circle;
		EntityText text;
	};
	bool deleted;
} Entity;

//// Canvas ////

typedef struct {
	da(Entity);
	size_t          start; // Index to when to start iterating the entities
	History         history;
	RenderTexture2D cache;
	bool            redraw;

	float zoom;  // visual factor of canvas' width
	Vector2 pan; // visual pan offset of x and y (in pixels)
} Canvas;

typedef struct {
	da(Canvas);
} Pages;

//// FXAA Shader for canvas ////

typedef struct {
	Shader shader;
	
	// shader variables
	int resolution; // vec2
} FXAAShader;

//// Global Context ////

typedef struct {
	Entity     current_entity;             // Current entity to be saved between frames
	Pages      pages;                      // Pages dynamic array
	FXAAShader fxaa;
	Canvas*    canvas;                     // Current canvas object
	size_t     timer,                      // General-purpose timer
	           current_page;               // Index of the current page selected
	Stroke     s;                          // Current stroke state
	Vector2    last_point,                 // Used to save the previous point clicked while holding LMB
	           pan_start,                  // Used to save the original pan state to be updated
	           mouse_last_position,
	           mouse_current_position;     // Auto-describing
	Mode       last_mode,                  // Last mode
	           mode;                       // Current mode
	bool       cancel,                     // Flag to cancel the current stroke action being done
	           typing,                     // When in text mode during typing, this flag is true
	           show_panel;                 // Show panel (toggle w/ F11)
} Context;

#endif
