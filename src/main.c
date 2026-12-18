#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "assets.c"
#include "inkpad.h"

#ifdef _WIN32
#    define INKPAD_HOME getenv("USERPROFILE")
#else
#    define INKPAD_HOME getenv("HOME")
#endif

// Dynamic Array (stole from nob: https://github.com/tsoding/nob.h)
#define da_reserve(da, expected_capacity)                                              \
    do {                                                                               \
        if ((expected_capacity) > (da)->capacity) {                                    \
            if ((da)->capacity == 0) {                                                 \
                (da)->capacity = 256;                                                  \
            }                                                                          \
            while ((expected_capacity) > (da)->capacity) {                             \
                (da)->capacity *= 2;                                                   \
            }                                                                          \
            (da)->items = realloc((da)->items, (da)->capacity * sizeof(*(da)->items)); \
            assert((da)->items != NULL && "Buy more RAM lol");                         \
        }                                                                              \
    } while (0)

// Append an item to a dynamic array
#define da_append(da, item)                  \
    do {                                     \
        da_reserve((da), (da)->count + 1);   \
        (da)->items[(da)->count++] = (item); \
    } while (0)


static Font global_font;

double clamped_increment(double x, double inc, double min, double max) {
    return ((x+inc) >= min && (x+inc) <= max)? inc : 0.0;
}

bool inkpad_color_eq(Color a, Color b) {
	return (a.r==b.r &&
			a.g==b.g &&
			a.b==b.b &&
			a.a==b.a);
}

bool check_boundingbox(Rectangle bb, Vector2 pos) {
    return (pos.x >= bb.x) &&
           (pos.x <= bb.x + bb.width) &&
           (pos.y >= bb.y) &&
           (pos.y <= bb.y + bb.height);
}

float point_segment_distance(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = { b.x - a.x, b.y - a.y };
    Vector2 ap = { p.x - a.x, p.y - a.y };
    float t = (ap.x * ab.x + ap.y * ab.y) / (ab.x * ab.x + ab.y * ab.y);
    t = fmaxf(0.0f, fminf(1.0f, t));
    Vector2 closest = { a.x + t * ab.x, a.y + t * ab.y };
    float dx = p.x - closest.x;
    float dy = p.y - closest.y;
    return sqrtf(dx*dx + dy*dy);
}
Vector2 inkpad_canvas_coordinate_apply(const Canvas* canvas, Vector2 coord) {
    return GetScreenToWorld2D(coord, canvas->camera);
}

Rectangle inkpad_canvas_rectangle_apply(const Canvas* canvas, Rectangle rect) {
    Vector2 topLeft = GetScreenToWorld2D((Vector2){ rect.x, rect.y }, canvas->camera);
    Vector2 bottomRight = GetScreenToWorld2D((Vector2){ rect.x + rect.width, rect.y + rect.height }, canvas->camera);
    return (Rectangle){
        topLeft.x,
        topLeft.y,
        bottomRight.x - topLeft.x,
        bottomRight.y - topLeft.y
    };
}

Rectangle inkpad_canvas_rectangle_restore(const Canvas* canvas, Rectangle rect) {
    Vector2 topLeft = GetWorldToScreen2D((Vector2){ rect.x, rect.y }, canvas->camera);
    Vector2 bottomRight = GetWorldToScreen2D((Vector2){ rect.x + rect.width, rect.y + rect.height }, canvas->camera);
    return (Rectangle){
        topLeft.x,
        topLeft.y,
        bottomRight.x - topLeft.x,
        bottomRight.y - topLeft.y
    };
}

Vector2 inkpad_canvas_coordinate_restore(const Canvas* canvas, Vector2 coord) {
    return GetWorldToScreen2D(coord, canvas->camera);
}

Rectangle inkpad_entity_calculate_bb(Entity entity, const Canvas* canvas) {
	Rectangle rect = {0};
	switch (entity.kind) {
	case ENTITY_PATH: {
		Vector2 max = {0};
		Vector2 min = {0};
		for (size_t i = 0; i < entity.path.count; i++) {
			Vector2 point = entity.path.items[i];
			if (i == 0) min = point;
			if (point.x >= max.x) max.x = point.x;
			if (point.y >= max.y) max.y = point.y;
			if (min.x >= point.x) min.x = point.x;
			if (min.y >= point.y) min.y = point.y;
		}
		rect = (Rectangle) {
			min.x - entity.stroke.thick/2,
			min.y - entity.stroke.thick/2,
			max.x - min.x + entity.stroke.thick,
			max.y - min.y + entity.stroke.thick,
		};
	} break;
	case ENTITY_LINE: {
		rect = (Rectangle) {
			fminf(entity.line.start.x, entity.line.end.x) - entity.stroke.thick/2,
			fminf(entity.line.start.y, entity.line.end.y) - entity.stroke.thick/2,
			fmaxf(entity.line.start.x, entity.line.end.x) - fminf(entity.line.start.x, entity.line.end.x) + entity.stroke.thick,
			fmaxf(entity.line.start.y, entity.line.end.y) - fminf(entity.line.start.y, entity.line.end.y) + entity.stroke.thick,
		};
	} break;
	case ENTITY_RECT: {
		rect = (Rectangle) {
			entity.rect.bb.x - entity.stroke.thick/2 - 5,
			entity.rect.bb.y - entity.stroke.thick/2 - 5,
			entity.rect.bb.width + entity.stroke.thick + 10,
			entity.rect.bb.height + entity.stroke.thick + 10,
		};
	} break;
	case ENTITY_CIRCLE: {
		rect = (Rectangle) {
			entity.circle.center.x - entity.circle.radius - entity.stroke.thick,
			entity.circle.center.y - entity.circle.radius - entity.stroke.thick,
			entity.circle.radius*2 + entity.stroke.thick*2,
			entity.circle.radius*2 + entity.stroke.thick*2,
		};
	} break;
	case ENTITY_TEXT: {
		Vector2 size = MeasureTextEx(global_font, entity.text.content, entity.stroke.thick * 2, 1.0f);
		rect = (Rectangle) {
			entity.text.position.x,
			entity.text.position.y - entity.stroke.thick,
			size.x,
			size.y,
		};
	} break;
	}
	rect = inkpad_canvas_rectangle_apply(canvas, rect);
	return rect;
}

void inkpad_entity_free(Entity* entity) {
	switch (entity->kind) {
	case ENTITY_PATH: {
		if (entity->path.items) free(entity->path.items);
		entity->path.items = NULL;
		entity->path.count = 0;
		entity->path.capacity = 0;
	} break;
	default:
		break;
	}
}

// gc: garbage-collect
void inkpad_canvas_history_gc(Canvas* canvas) {
	History* history = &canvas->history;
	if (history->top < history->count) {
		for (size_t i = history->top; i < history->count; i++) {
			Action action = history->items[i];
			if (action.kind == ACTION_ADD_ENTITY) {
				TraceLog(LOG_INFO, "Deallocating unreachable entity #%zu", action.entity_index+1);
				inkpad_entity_free(&canvas->items[action.entity_index]);
			}
		}
		history->count = history->top;
	}
}

Entity inkpad_canvas_entity_apply(const Canvas* canvas, Entity entity) {
	Entity applied = entity;
	applied.stroke.thick *= (float)1/canvas->camera.zoom;
	switch (applied.kind) {
	case ENTITY_PATH: {
		for (size_t i = 0; i < applied.path.count; ++i) {
			applied.path.items[i] = inkpad_canvas_coordinate_apply(canvas, applied.path.items[i]);
		}
	} break;
	case ENTITY_LINE: {
		applied.line.start = inkpad_canvas_coordinate_apply(canvas, applied.line.start);
		applied.line.end = inkpad_canvas_coordinate_apply(canvas, applied.line.end);
	} break;
	case ENTITY_RECT: {
		Vector2 resolved = inkpad_canvas_coordinate_apply(canvas, (Vector2){applied.rect.bb.x, applied.rect.bb.y});
		applied.rect.bb.x = resolved.x;
		applied.rect.bb.y = resolved.y;
	} break;
	case ENTITY_CIRCLE: {
		applied.circle.center = inkpad_canvas_coordinate_apply(canvas, applied.circle.center);
		applied.circle.radius *= (float)1/canvas->camera.zoom;
	} break;
	case ENTITY_TEXT: {
		applied.text.position = inkpad_canvas_coordinate_apply(canvas, applied.text.position);
	} break;
	default: {
	} break;
	}
	return applied;
}

void inkpad_canvas_add_entity(Canvas* canvas, Entity entity) {
	History* history = &canvas->history;

	inkpad_canvas_history_gc(canvas);

	size_t entity_index = canvas->count;
	da_append(canvas, inkpad_canvas_entity_apply(canvas, entity));
	
	da_append(history, ((Action) {
		.kind = ACTION_ADD_ENTITY,
		.entity_index = entity_index,
	}));
	history->top++;
	
	canvas->redraw = true;
}

void inkpad_canvas_remove_entity(Canvas* canvas, size_t index) {
	History* history = &canvas->history;
	
	inkpad_canvas_history_gc(canvas);

	canvas->items[index].deleted = true;
	da_append(history, ((Action) {
		.kind = ACTION_REMOVE_ENTITY,
		.entity_index = index,
	}));
	history->top++;	
	canvas->redraw = true;
}

void inkpad_canvas_clear(Canvas* canvas) {
	History* history = &canvas->history;

	inkpad_canvas_history_gc(canvas);

	da_append(history, ((Action) {
		.kind = ACTION_CLEAR,
		.canvas_start = canvas->start
	}));
	history->top++;
	canvas->start = canvas->count;
	canvas->redraw = true;
}


bool inkpad_canvas_history_undo(Canvas* canvas) {
	History* history = &canvas->history;
	if (history->top <= 0) return false;
	Action action = history->items[--history->top];
	switch (action.kind) {
	case ACTION_ADD_ENTITY: {
		canvas->count--;
	} break;
	case ACTION_REMOVE_ENTITY: {
		canvas->items[action.entity_index].deleted = false;
	} break;
	case ACTION_CLEAR: {
		canvas->start = action.canvas_start;
	} break;
	}
	canvas->redraw = true;
	return true;
}

bool inkpad_canvas_history_redo(Canvas* canvas) {
	History* history = &canvas->history;
	if (history->top >= history->count) return false;
	Action action = history->items[history->top++];
	switch (action.kind) {
	case ACTION_ADD_ENTITY: {
		canvas->count++;
	} break;
	case ACTION_REMOVE_ENTITY: {
		canvas->items[action.entity_index].deleted = true;
	} break;
	case ACTION_CLEAR: {
		canvas->start = canvas->count;
	} break;
	}
	canvas->redraw = true;
	return true;
}

bool inkpad_entity_collision(Context* context, Vector2 position, size_t* target) {
	Canvas* canvas = context->canvas;
	for (size_t i = canvas->start; i < canvas->count; i++) {
		Entity entity = canvas->items[i];
		if (entity.deleted) continue;
		switch (entity.kind) {
		case ENTITY_PATH: {
			for (size_t j = 1; j < entity.path.count; j++) {
				Vector2 a = entity.path.items[j-1];
				Vector2 b = entity.path.items[j];
				float d = point_segment_distance(position, a, b);
				if (d <= entity.stroke.thick/2) {
					*target = i;
					return true;
				}
			}
		} break;
		case ENTITY_LINE: {
			if (point_segment_distance(position, entity.line.start, entity.line.end) <= entity.stroke.thick/2) {
				*target = i;
				return true;
			}
		} break;
		case ENTITY_RECT: {
		    Rectangle inner = entity.rect.bb;
			Rectangle outer = {
		        entity.rect.bb.x - entity.stroke.thick/2,
		        entity.rect.bb.y - entity.stroke.thick/2,
		        entity.rect.bb.width  + entity.stroke.thick,
		        entity.rect.bb.height + entity.stroke.thick,
		    };
		    if (check_boundingbox(outer, position) && !check_boundingbox(inner, position)) {
		        *target = i;
		        return true;
		    }
		} break;
		case ENTITY_CIRCLE: {
			size_t dist = Vector2Distance(position, entity.circle.center);
			size_t r = entity.circle.radius;
			if (dist <= r + entity.stroke.thick && dist >= r) {
				*target = i;
				return true;
			}
		} break;
		case ENTITY_TEXT: {
			if (check_boundingbox(entity.bb, position)) {
				*target = i;
				return true;
			}
		} break;
		}
	}
	return false;
}

void inkpad_draw_message(unsigned int x, unsigned int y, const char* text) {
	DrawText(text, x, y, 25, WHITE);
}

void inkpad_show_stroke_tooltip(Vector2 position, const char* title, const char* text) {
	Vector2 title_size = MeasureTextEx(global_font, title, 24.0f, 1.0f);
	Vector2 text_size = MeasureTextEx(global_font, text, 20.0f, 1.0f);
	int biggest_width = title_size.x >= text_size.x ? title_size.x : text_size.x;
	int pad = 5;
	Rectangle frame = (Rectangle){
		position.x,
		position.y,
		biggest_width + pad*2,
		pad + title_size.y + text_size.y + pad
	};
	Vector2 title_position = {
		position.x + pad,
		position.y + pad,
	};
	Vector2 text_position = {
		position.x + pad,
		position.y + title_size.y + pad,
	};
	DrawRectangleLinesEx(frame, 2.0f, GRAY);
	DrawTextEx(global_font, title, title_position, 24.0f, 1.0f, WHITE);
	DrawTextEx(global_font, text, text_position, 20.0f, 1.0f, GRAY);
}

void inkpad_draw_basic_metadata(Context* context, Rectangle* bb) {
	int w = 50;
	int h = 50;
	int x = bb->x;
	int y = bb->y;
	Stroke* s = &context->s;
	DrawTextEx(global_font, "MODE", (Vector2) { x, y }, 18.0f, 1.0f, GRAY);
	y += 18;
	Vector2 texpos = (Vector2) { x + w + 5, y };
	const char* text = "Unknown";
	const char* extra = "";
	DrawRectangleLines(x, y, w, h, GRAY);
	switch (context->mode) {
	case MODE_DRAW: {
		DrawCircleV((Vector2) { x + w/2, y + h/2 }, s->thick/2, s->color);
		text = "Draw";
		extra = s->smoothness > 0 ? "Smooth stroke" : "";
	} break;
	case MODE_LINE: {
		DrawCircleV((Vector2) { x + w/2, y + h/2 }, s->thick/2, s->color);
		DrawCircleLines(x + w/2, y + h/2, s->thick/2+4, s->color);
		text = "Line";
		extra = TextFormat("%.0f Px", s->thick);
	} break;
	case MODE_ERASE: {
		DrawCircleLines(x + w/2, y + h/2, s->thick/2, s->color);
		DrawCircleLines(x + w/2, y + h/2, s->thick/2+4, s->color);
		text = "Erase";
		extra = TextFormat("%.0f Px", s->thick);
	} break;
	case MODE_TEXT: {
		int text_size = 50;
		Vector2 size = MeasureTextEx(global_font, "Aa", text_size, 1.0f);
		DrawRectangleLines(x, y, w, h, s->color);
		DrawTextEx(global_font, "Aa", (Vector2) { x + w/2 - size.x/2, y + h/2 - size.y/2 }, text_size, 1.0f, s->color);
		text = "Text";
		extra = TextFormat("%.0f Px", s->thick*2);
	} break;
	case MODE_RECT: {
		DrawRectangle(x + w/2 - s->thick/2, y + h/2 - s->thick/2, s->thick, s->thick, s->color);
		DrawRectangleLines(x + w/2 - s->thick/2 - 4, y + h/2 - s->thick/2 - 4, s->thick + 8, s->thick + 8, s->color);
		text = "Rect";
		extra = TextFormat("%.0f Px", s->thick);
	} break;
	case MODE_CIRCLE: {
		DrawCircleV((Vector2) { x + w/2, y + h/2 }, s->thick/2, s->color);
		text = "Circle";
		extra = TextFormat("%.0f Px", s->thick);
	} break;
	}
	DrawTextEx(global_font, text, texpos, 30.0f, 1.0f, WHITE);
	DrawTextEx(global_font, extra, (Vector2) { texpos.x, texpos.y + 30 }, 19.0f, 1.0f, GRAY);
	bb->x += w + 150;
}

void inkpad_draw_color_option(Rectangle dimensions, bool selected, Color color) {
	DrawRectangle(dimensions.x, dimensions.y, dimensions.width, dimensions.height, color);
	DrawRectangleLinesEx(dimensions, selected ? 4.0f : 1.0f, WHITE);
}

void inkpad_draw_color_tooltip(Vector2 position, Vector2 color_dimensions, const char* title, Color color) {
	Vector2 title_size = MeasureTextEx(global_font, title, 24.0f, 1.0f);
	int biggest_width = title_size.x >= color_dimensions.x ? title_size.x : color_dimensions.x;
	int pad = 5;
	Rectangle frame = (Rectangle){
		position.x,
		position.y,
		biggest_width + pad*2,
		pad + title_size.y + color_dimensions.y + pad
	};
	Vector2 title_position = {
		position.x + pad,
		position.y + pad,
	};
	Rectangle color_rectangle = {
		position.x + pad,
		position.y + title_size.y + pad,
		color_dimensions.x,
		color_dimensions.y
	};
	DrawRectangleLinesEx(frame, 2.0f, GRAY);
	DrawTextEx(global_font, title, title_position, 24.0f, 1.0f, WHITE);
	inkpad_draw_color_option(color_rectangle, false, color);
}

void inkpad_draw_page_option(Rectangle bb, bool selected, const char* text) {
	int x = bb.x;
	int y = bb.y;
	int w = bb.width;
	int h = bb.height;
	if (selected) DrawRectangle(x, y, w, h, (Color) { 10, 230, 10, 255 });
	DrawRectangleLines(x-1, y-1, w + 2, h + 2, WHITE);
	DrawTextEx(global_font, text, (Vector2) { x+5, y+5 }, 21.0f, 1.0f, WHITE);
}

void inkpad_draw_path(Vector2 start, Vector2 end, Stroke s) {
	float thick = s.thick;
	Color color = s.color;
	DrawCircleV(start, thick/2, color);
	DrawLineEx(start, end, thick, color);
	DrawCircleV(end, thick/2, color);
}

void inkpad_draw_line(Vector2 start, Vector2 end, Stroke s) {
	DrawCircleV(start, s.thick/2, s.color);
	DrawLineEx(start, end, s.thick, s.color);
	DrawCircleV(end, s.thick/2, s.color);
}

void inkpad_draw_rect(Rectangle rect, Stroke s) {
	DrawRectangleRoundedLinesEx(rect, 0.01f, 15, s.thick, s.color);
}

// Main draw function that handles when you click LMB
void inkpad_draw(Context* context) {
	Stroke* s = &context->s;
	Vector2* last_point = &context->last_point;
	Vector2 mouse_current_position = context->mouse_current_position;
	Vector2 mouse_last_position = context->mouse_last_position;
	Entity* ent = &context->current_entity;

	bool entity_done = false;
	
	ent->stroke = *s;
	
	switch (context->mode) {
	case MODE_DRAW:
		ent->kind = ENTITY_PATH;
		if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
			ent->bb = inkpad_entity_calculate_bb(*ent, context->canvas);
			entity_done = true;
		}
		
		if (s->smoothness > 0) {
			if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
				*last_point = mouse_current_position;
			}
			if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
				Vector2 dir = {
					context->mouse_current_position.x - context->last_point.x,
					context->mouse_current_position.y - context->last_point.y,
				};
				float leash = (float)s->smoothness;
				float dist = sqrtf(dir.x*dir.x + dir.y*dir.y);
				if (dist > leash) {
				    float t = (dist - leash) / (float)dist;
				    Vector2 prev = context->last_point;
				    context->last_point.x += dir.x * t;
				    context->last_point.y += dir.y * t;
				    da_append(&ent->path, prev);
				    da_append(&ent->path, context->last_point);
				}
			}
			break;
		}
		// Fall to the non-smooth draw
		if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
			da_append(&ent->path, mouse_last_position);
		    da_append(&ent->path, mouse_current_position);
		}
		break;
	case MODE_LINE:
		ent->kind = ENTITY_LINE;
		
		if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
			*last_point = mouse_current_position;
		
		if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
			ent->line.start = *last_point;
			ent->line.end = mouse_current_position;
			ent->bb = inkpad_entity_calculate_bb(*ent, context->canvas);
			entity_done = true;
		}
		break;
	case MODE_RECT:
		ent->kind = ENTITY_RECT;
		if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
			*last_point = mouse_current_position;
		
		if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
			if (context->cancel) {
				context->cancel = false;
				break;
			}

			Rectangle rect = {0};
			
			if (mouse_current_position.x < last_point->x) {
				rect.width = last_point->x - mouse_current_position.x;
				rect.x = mouse_current_position.x;
			} else {	
				rect.width = mouse_current_position.x - last_point->x;
				rect.x = last_point->x;
			}
			
			if (mouse_current_position.y < last_point->y) {
				rect.height = last_point->y - mouse_current_position.y;
				rect.y = mouse_current_position.y;
			} else {
				rect.height = mouse_current_position.y - last_point->y;
				rect.y = last_point->y;
			}

			ent->rect.bb = rect;
			ent->bb = inkpad_entity_calculate_bb(*ent, context->canvas);
			entity_done = true;
		}
		break;
	case MODE_TEXT:
		ent->kind = ENTITY_TEXT;
		if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
			*last_point = mouse_current_position;
			context->typing = true;
		}
		
		if (context->typing) {
			if (context->cancel) {
				context->typing = false;
				memset(ent->text.content, 0, sizeof(ent->text.content));
				context->cancel = false;
				break;
			}
			if (IsKeyPressed(KEY_ENTER)) {
				ent->text.position = *last_point;
				context->typing = false;
				ent->bb = inkpad_entity_calculate_bb(*ent, context->canvas);
				entity_done = true;
			} else if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
				int last = strlen(ent->text.content) > 0 ? strlen(ent->text.content)-1 : 0;
				ent->text.content[last] = 0;
			} else {
				int key = GetCharPressed();
				while (key > 0) {
					size_t buf_len = strlen(ent->text.content);
					size_t rune_len = 0;
					const char *utf8 = CodepointToUTF8(key, &rune_len);

					if ((buf_len+rune_len) >= MAX_TEXT_SIZE) break;
					for (size_t c = 0, i = buf_len; c < rune_len; c++, i++)
						ent->text.content[i] = utf8[c];
				    key = GetCharPressed();
				}
			}
		}
		break;
	case MODE_ERASE: {
		size_t entity_index = 0;
		Vector2 resolved_mouse_position = inkpad_canvas_coordinate_apply(context->canvas, mouse_current_position);
		if (inkpad_entity_collision(context, resolved_mouse_position, &entity_index)) {
			Rectangle bb = inkpad_canvas_rectangle_restore(context->canvas, context->canvas->items[entity_index].bb);
			printf("%f %f\n", bb.x, bb.y);
			DrawRectangleLinesEx(bb, 1.0f, WHITE);
			if (IsMouseButtonDown(MOUSE_LEFT_BUTTON))
				inkpad_canvas_remove_entity(context->canvas, entity_index);
		}
	} break;
	case MODE_CIRCLE:
		ent->kind = ENTITY_CIRCLE;
		if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			*last_point = mouse_current_position;
		}
		if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
			if (context->cancel) {
				context->cancel = false;
				break;
			}
			int a, b, c;
			a = last_point->y - mouse_current_position.y;
			b = last_point->x - mouse_current_position.x;
			c = sqrt(a*a + b*b);
			ent->circle.center = *last_point;
			ent->circle.radius = c;
			ent->bb = inkpad_entity_calculate_bb(*ent, context->canvas);
			entity_done = true;
		}
		break;
	}
	if (entity_done) {
		inkpad_canvas_add_entity(context->canvas, context->current_entity);
		TraceLog(LOG_INFO, "Added entity #%zu", context->canvas->count);
		memset(&context->current_entity, 0, sizeof(Entity));
	}
}

// Function to handle the drawing of the stroke before you press LMB (preview)
void inkpad_draw_preview(Context* context) {
	Vector2 pos = context->mouse_current_position;
	Vector2* last_point = &context->last_point;
	Stroke* s = &context->s;
	Entity entity = context->current_entity;
	Entity* ent = &context->current_entity;
	
	Color c = IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? s->color : WHITE;
	
	switch (context->mode) {
	case MODE_DRAW:
		if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && entity.kind == ENTITY_PATH && entity.path.count > 0) {
			for (size_t j = 0; j < entity.path.count - 1; j++) {
				inkpad_draw_path(entity.path.items[j], entity.path.items[j+1], entity.stroke);
			}
		}
		if (s->smoothness > 0) {
			if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
				DrawLineV(context->last_point, context->mouse_current_position, c);
				DrawCircleLinesV(context->last_point, s->thick/2 + 5, WHITE);
			} else {
				DrawCircleLinesV(pos, s->thick/2, c);
			}
			break;
		}
		DrawCircleLinesV(pos, s->thick/2, c);
		break;
	case MODE_LINE:
		DrawCircle(pos.x, pos.y, 2.0f, c);

		DrawLineEx((Vector2) { pos.x - s->thick/2, pos.y }, (Vector2) { pos.x + s->thick/2, pos.y }, 1.0f, c);
		DrawLineEx((Vector2) { pos.x, pos.y - s->thick/2 }, (Vector2) { pos.x, pos.y + s->thick/2 }, 1.0f, c);
		if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
			inkpad_draw_line(*last_point, pos, (Stroke) {
				1.0f,
				WHITE,
				0
			});
		}
		break;
	case MODE_RECT:
		DrawRectangleLinesEx((Rectangle) { pos.x - s->thick/2, pos.y - s->thick/2, s->thick, s->thick }, 1.0f, c);
		DrawCircle(pos.x, pos.y, 1.0f, c);
		
		if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
			if (IsKeyPressed(CANCEL_KEY)) context->cancel = true;
			if (context->cancel) break;
 			Rectangle rect = {0};
			if (pos.x < last_point->x) {
				rect.width = last_point->x - pos.x;
				rect.x = pos.x;
			} else {
				rect.width = pos.x - last_point->x;
				rect.x = last_point->x;
			}
			if (pos.y < last_point->y) {
				rect.height = last_point->y - pos.y;
				rect.y = pos.y;
			} else {
				rect.height = pos.y - last_point->y;
				rect.y = last_point->y;
			}
			inkpad_draw_rect(rect, (Stroke) {
				1.0f,
				WHITE,
				0
			});
		}
		break;
	case MODE_TEXT:
		DrawLineEx((Vector2) { pos.x, pos.y - s->thick/2 }, (Vector2) { pos.x, pos.y + s->thick/2 }, 3.0f, c);
		if (context->typing) {
			if (IsKeyPressed(CANCEL_KEY)) context->cancel = true;
			if (context->cancel) break;
			if (IsKeyPressed(KEY_ENTER)) break;
			int text_wid;
			int text_size = s->thick*2;
			int pad = 15;
			int cursor_wid = text_size/2;
			if (*(ent->text.content) == 0) {
				const char* msg = "Start typing...";
				text_wid = MeasureTextEx(global_font, msg, text_size, 1.0f).x;
				DrawTextEx(
					global_font,
					msg,
					(Vector2) { last_point->x, last_point->y - text_size/2 },
					text_size,
					2.0f,
					GRAY
				);
				DrawLineEx(
					(Vector2) {
						last_point->x,
						last_point->y + text_size/2
					}, // x
					(Vector2) {
						last_point->x + cursor_wid,
						last_point->y + text_size/2,
					}, // y
					3.0f,
					c
				);
			} else {
				text_wid = MeasureTextEx(global_font, ent->text.content, text_size, 1.0f).x;
				DrawTextEx(
					global_font,
					ent->text.content,
					(Vector2) { last_point->x, last_point->y - text_size/2 },
					text_size,
					1.0f,
					WHITE
				);
				DrawLineEx(
					(Vector2) {
						last_point->x + text_wid,
						last_point->y + text_size/2
					}, // x
					(Vector2) {
						last_point->x + text_wid + cursor_wid,
						last_point->y + text_size/2,
					}, // y
					3.0f,
					c
				);
			}
			DrawRectangleLines(
				last_point->x               - pad,
				last_point->y - text_size/2 - pad,
				text_wid      + cursor_wid  + pad*2,
				text_size                   + pad*2,
				s->color
			);
		}
		break;
	case MODE_ERASE:
		DrawLineEx((Vector2) { pos.x - s->thick/2, pos.y - s->thick/2 }, (Vector2) { pos.x + s->thick/2, pos.y + s->thick/2 }, 2.0f, WHITE);
		DrawLineEx((Vector2) { pos.x + s->thick/2, pos.y - s->thick/2 }, (Vector2) { pos.x - s->thick/2, pos.y + s->thick/2 }, 2.0f, WHITE);
		break;
	case MODE_CIRCLE:
		DrawRing(pos, s->thick/2, s->thick/1.5, 0.0f, 360.0f, 30, c);
		DrawCircle(pos.x, pos.y, 1.0f, c);
		if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
			if (IsKeyPressed(CANCEL_KEY)) context->cancel = true;
			if (context->cancel) break;
			DrawLineEx(*last_point, pos, 1.5f, WHITE);
			int a, b, len;
			a = last_point->y - pos.y;
			b = last_point->x - pos.x;
			len = sqrt(a*a + b*b);
			DrawCircleLinesV(*last_point, len, WHITE);
		}
		break;
	}
}

void inkpad_debug_text(char* txt, int x, int y) {
	DrawTextEx(global_font, txt, (Vector2) { x, y }, 20.0f, 1.0f, GREEN);
}

void inkpad_pages_remove_ordered(Context* ctx, size_t index) {
	UnloadRenderTexture(ctx->pages.items[index].cache);
	for (size_t i = index+1; i < ctx->pages.count; i++) {
		ctx->pages.items[i-1] = ctx->pages.items[i];
	}
	ctx->pages.count--;			
}

Canvas inkpad_create_canvas(void) {
	Canvas c = (Canvas){
		.cache = LoadRenderTexture(GetScreenWidth(), GetScreenHeight()),
		.redraw = false,
		.camera = {0}
	};
	c.camera.zoom = 1.0f;
	SetTextureWrap(c.cache.texture, TEXTURE_WRAP_CLAMP);
	BeginTextureMode(c.cache);
		ClearBackground(DEFAULT_CANVAS_BG);
	EndTextureMode();
	return c;
}

void inkpad_draw_panel(
	Context* context,
	Color* color_options,
	int n_color_options
) {
	DrawRectangle(0, GetScreenHeight() - PANEL_HEIGHT, GetScreenWidth(), PANEL_HEIGHT, DEFAULT_PANEL_BG);
	
	// Version Information
	Vector2 size = MeasureTextEx(global_font, VERSION_NAME, 15.0f, 1.0f);
	DrawTextEx(
		global_font,
		VERSION_NAME,
		(Vector2) {
			GetScreenWidth()-size.x,
			GetScreenHeight()-size.y
		},
		15.0f,
		1.0f,
		GRAY
	);
	
	Rectangle bb = { PANEL_PADDING, GetScreenHeight() - PANEL_HEIGHT + PANEL_PADDING, 0, 0 };
	inkpad_draw_basic_metadata(context, &bb);

	Vector2 button_size = { 38, 38 };

	// Color options
	// BB means Bounding Box, not Bubble Gum! You bastard!	size_t len = n_color_options;
	bb = (Rectangle) { bb.x, GetScreenHeight() - PANEL_HEIGHT/2 - button_size.y/2, button_size.x, button_size.y };
	for (int i = 0; i < n_color_options; i++) {
		bool selected = inkpad_color_eq(context->s.color, color_options[i]);
		inkpad_draw_color_option(bb, selected, color_options[i]);
		if (check_boundingbox(bb, context->mouse_current_position) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
			context->s.color = color_options[i];
		}
		bb.x += bb.width;
	}
	
	bb.x += PANEL_PADDING;

	// Page options
	for (size_t i = 0; i < context->pages.count; i++) {
		inkpad_draw_page_option(bb, (size_t)context->current_page == i, TextFormat("%zu", i+1));
		if (check_boundingbox(bb, context->mouse_current_position)) {
			if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) { // right click to remove
				if (context->pages.count > 1) {
					inkpad_pages_remove_ordered(context, i);
					if (context->current_page == i) {
						context->current_page--;
						context->canvas = &context->pages.items[context->current_page];
					}
				}
			} else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
				context->current_page = i;
				context->canvas = &context->pages.items[context->current_page];
			}
		}
		bb.x += bb.width;
	}
	// Add page button
	inkpad_draw_page_option(bb, false, "+");
	if (check_boundingbox(bb, context->mouse_current_position) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
		da_append(&context->pages, inkpad_create_canvas());
	}
}

// Render canvas' cache texture on the screen
void inkpad_render_canvas(const Context* context, int x, int y) {
	Canvas canvas = *context->canvas;
	BeginMode2D(canvas.camera);
		Texture2D tex = canvas.cache.texture;
		DrawTextureRec(
			tex,
			(Rectangle){
				0.0f, 0.0f,
				(float)tex.width,
				(float)-tex.height
			}, // Flipped rectangle to fix OpenGL's coordinate system
			(Vector2){ x, y },
			WHITE
		);
		Rectangle canvas_bounds = {
			-1.0f,
			-1.0f,
			(float)tex.width+2,
			(float)tex.height+2
		};
		float border_thickness = 1.0f / context->canvas->camera.zoom;
		DrawRectangleLinesEx(canvas_bounds, border_thickness, WHITE);
	EndMode2D();
}

// Redraw the canvas' elements into its cache texture if refresh is needed
void inkpad_refresh_canvas(Context* context) {
	Canvas* canvas = context->canvas;
	if (!canvas->redraw) return;

	float resolution[] = { (float)canvas->cache.texture.width, (float)canvas->cache.texture.height };
	SetShaderValue(context->fxaa.shader, context->fxaa.resolution, resolution, SHADER_UNIFORM_VEC2);
	
	BeginTextureMode(canvas->cache);
	ClearBackground(DEFAULT_CANVAS_BG);
	for (size_t i = canvas->start; i < canvas->count; i++) {
		Entity entity = canvas->items[i];
		if (entity.deleted) continue;
		switch (entity.kind) {
		case ENTITY_PATH: {
			if (entity.path.count <= 0) break;
			for (size_t j = 0; j < entity.path.count - 1; j++) {
				inkpad_draw_path(entity.path.items[j], entity.path.items[j+1], entity.stroke);
			}
		} break;
		case ENTITY_LINE: {
			inkpad_draw_line(entity.line.start, entity.line.end, entity.stroke);
		} break;
		case ENTITY_RECT: {
			inkpad_draw_rect(entity.rect.bb, entity.stroke);
		} break;
		case ENTITY_CIRCLE: {
			DrawRing(entity.circle.center, entity.circle.radius, entity.circle.radius + entity.stroke.thick, 0, 360, 60, entity.stroke.color);
		} break;
		case ENTITY_TEXT: {
			Vector2 offset_text_pos = {
				entity.text.position.x,
				entity.text.position.y - entity.stroke.thick
			};
			DrawTextEx(global_font, entity.text.content, offset_text_pos, entity.stroke.thick * 2, 1.0f, entity.stroke.color);
		} break;
		}
	}
	canvas->redraw = false;
	EndBlendMode();
	EndTextureMode();
}

bool inkpad_main(Context* context) {
	static Color color_options[] = COLOR_OPTIONS;

	context->mouse_current_position = GetMousePosition();

	Vector2 world_mouse = GetScreenToWorld2D(
		context->mouse_current_position,
		context->canvas->camera
	);
	
	int viewport_height = GetScreenHeight() - (context->show_panel ? PANEL_HEIGHT : 0) - context->s.thick / 2;
	bool in_viewport =
		context->mouse_current_position.x >= 0 &&
		context->mouse_current_position.x < GetScreenWidth() &&
		context->mouse_current_position.y >= 0 &&
		context->mouse_current_position.y < viewport_height;
	
	bool is_on_canvas = in_viewport && check_boundingbox(
		(Rectangle) {
			0, 0,
			(float)context->canvas->cache.texture.width,
			(float)context->canvas->cache.texture.height
		},
		world_mouse
	);
	if (is_on_canvas) {
		inkpad_draw(context);
	}

	// Canvas rendered image drawing
	ClearBackground(DEFAULT_APP_BG);

	BeginShaderMode(context->fxaa.shader);
		inkpad_render_canvas(context, 0, 0);
		if (context->canvas->redraw) {
			inkpad_refresh_canvas(context);
			inkpad_render_canvas(context, 0, 0);
		}
	EndShaderMode();

	if (context->show_panel) inkpad_draw_panel(
		context,
		color_options,
		sizeof(color_options)/sizeof(Color)
	);
	
	// Show Coordinates
	char pos_text[32];
	sprintf(pos_text, "X: %.0f Y: %.0f", context->mouse_current_position.x, context->mouse_current_position.y);
	DrawTextEx(global_font, pos_text, (Vector2) { 10, 10 }, 15.0f, 1.0f, WHITE);

	// Page number
	const char* page_number_text = TextFormat("%zu/%d", context->current_page+1, context->pages.count);
	int height = MeasureTextEx(global_font, page_number_text, 25.0f, 1.0f).y;
	DrawTextEx(
		global_font,
		page_number_text,
		(Vector2) {
			PANEL_PADDING,
			GetScreenHeight() - (context->show_panel ? PANEL_HEIGHT : 0) - height - PANEL_PADDING
		},
		25.0f,
		1.0f,
		WHITE
	);
	// Input
	if (!context->typing && is_on_canvas) {
		if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
			Vector2 delta = GetMouseDelta();
			context->canvas->camera.target.x -= delta.x / context->canvas->camera.zoom;
		    context->canvas->camera.target.y -= delta.y / context->canvas->camera.zoom;
			inkpad_show_stroke_tooltip(context->mouse_current_position, "Viewport pan", TextFormat("%.2f, %.2f", context->canvas->camera.target.x, context->canvas->camera.target.y));
		}

		// Zoom in and out
		if (IsKeyDown(KEY_LEFT_CONTROL)) {
			inkpad_show_stroke_tooltip(context->mouse_current_position, "Viewport zoom", TextFormat("%.2fx", context->canvas->camera.zoom));
			context->canvas->camera.zoom += GetMouseWheelMove()*0.07f*context->canvas->camera.zoom;
		}
		
		// Thickness Operations
		if (IsKeyPressed(KEY_ONE))   context->s.thick = DEFAULT_THICK;
		if (IsKeyPressed(KEY_FIVE))  context->s.thick = MAXIMUM_THICK;
		if (IsKeyPressed(KEY_ZERO))  context->s.thick = MINIMUM_THICK;

		// Fullscreen and window resizing
		if (IsKeyPressed(KEY_F11)) {
			context->show_panel = !context->show_panel;
		}
		
		if (IsWindowResized()) {
			
		}

		// Quit and Cancel key
		if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Q)) return false;

		// Undo
		if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Z)) {
			inkpad_canvas_history_undo(context->canvas);
		}

		// Redo
		if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Y))
			inkpad_canvas_history_redo(context->canvas);
		
		// Change Thickness by Mouse wheel (LEFT ALT)
		if (IsKeyDown(KEY_LEFT_ALT)) {
			double wheel = GetMouseWheelMove() * 4;
			context->s.thick += clamped_increment(context->s.thick, wheel, MINIMUM_THICK, MAXIMUM_THICK);
			Vector2 pos = (Vector2){context->mouse_current_position.x, context->mouse_current_position.y};
			char* title = "Thickness";
			switch (context->mode) {
			case MODE_TEXT: {
				title = "Font size";
			} break;
			default: break;
			}
			inkpad_show_stroke_tooltip(pos, title, TextFormat("%.0f Px", context->s.thick));
		}

		// Change color by Mouse wheel (TAB)
		if (IsKeyDown(KEY_TAB)) {
			int wheel = (int)GetMouseWheelMove();
			size_t len = sizeof(color_options)/sizeof(Color);
			Color color = context->s.color;
			size_t index = 0;
			for (size_t i = 0; i < len; i++) {
				if (inkpad_color_eq(color, color_options[i])) {
					index = i;
				}
			}
			Vector2 pos = context->mouse_current_position;

			size_t selected = (index-wheel);
			inkpad_draw_color_tooltip((Vector2){pos.x, pos.y}, (Vector2){40, 40}, "Color", color);					
			context->s.color = color_options[selected <= len ? selected : len-1];
		}

		// Stroke smoothness by Mouse wheel
		if (IsKeyDown(KEY_S) && context->mode == MODE_DRAW) {
			double wheel = GetMouseWheelMove();
			context->s.smoothness += clamped_increment(context->s.smoothness, wheel, 0, MAX_SMOOTH_LEASH_SIZE);
			DrawCircleLinesV(context->mouse_current_position, context->s.smoothness, context->s.color);
			Vector2 pos = (Vector2){context->mouse_current_position.x, context->mouse_current_position.y};
			inkpad_show_stroke_tooltip(pos, "Smooth stroke", TextFormat("%i Px", context->s.smoothness));
		}
		
		// Quick erase
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
		{ context->last_mode = context->mode;
		  context->mode = MODE_ERASE;
		  context->s.thick *= 2;
	    }
		if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
		{ context->mode = context->last_mode;
	      context->s.thick /= 2;
		}

		// Quick line
	    if (IsKeyPressed(KEY_LEFT_SHIFT))
	    { context->last_mode = context->mode;
	      context->mode = MODE_LINE;
	    }
		if (IsKeyReleased(KEY_LEFT_SHIFT)) context->mode = context->last_mode;

		// Modes
		if (IsKeyPressed(KEY_A)) context->mode = MODE_DRAW;
		if (IsKeyPressed(KEY_L)) context->mode = MODE_LINE;
		if (IsKeyPressed(KEY_X)) {
			if (IsKeyDown(KEY_LEFT_CONTROL))
				inkpad_canvas_clear(context->canvas);
			else
				context->mode = MODE_ERASE;
		}
		if (IsKeyPressed(KEY_SPACE)) context->mode = MODE_TEXT;
		if (IsKeyPressed(KEY_R))     context->mode = MODE_RECT;
		if (IsKeyPressed(KEY_C))     context->mode = MODE_CIRCLE;

		// Page shortcuts
		if (IsKeyPressed(KEY_PERIOD))
		{ size_t len = context->pages.count;
		  context->current_page = context->current_page < len-1 ? context->current_page + 1 : context->current_page;
	      context->canvas = &context->pages.items[context->current_page];
		}
		if (IsKeyPressed(KEY_COMMA))
		{ context->current_page = context->current_page > 0 ? context->current_page - 1 : context->current_page;
	      context->canvas = &context->pages.items[context->current_page];
		}
	}
	
	// Draw stroke preview
	if (!is_on_canvas)
		ShowCursor();
	else {
		HideCursor();
		inkpad_draw_preview(context);
	}
	
	context->mouse_last_position = context->mouse_current_position;
	
	return true;
}

const char* inkpad_load_bytes_as_cstring(char* bytes, size_t size) {
	char* data = malloc(size+1);
	memcpy(data, bytes, size);
	data[size] = 0;
	// leaks memory but who cares am I right?
	return (const char*)data;
}

void inkpad_context_init(Context* context) {
	context->s = (Stroke){
		.thick = DEFAULT_THICK,
		.color = GREEN,
		.smoothness = DEFAULT_SMOOTH_LEASH_SIZE,
	};
	context->mode = MODE_DRAW;
	Pages pages = {0};
	for (size_t i = 0; i < DEFAULT_N_PAGES; i++) {
		Canvas c = inkpad_create_canvas();
		da_append(&pages, c);
	}
	context->pages = pages;
	context->current_page = 0;
	context->canvas = &context->pages.items[context->current_page];
	context->show_panel = true;

	// Loading FXAA shader
	const char* glsl = inkpad_load_bytes_as_cstring(INKPAD_FILE_DATA_fxaa_fs, INKPAD_FILE_SIZE_fxaa_fs);
	context->fxaa.shader = LoadShaderFromMemory(0, glsl);
	context->fxaa.resolution = GetShaderLocation(context->fxaa.shader, "renderResolution");
	float resolution[2] = { (float)GetScreenWidth(), (float)GetScreenHeight() };
	SetShaderValue(context->fxaa.shader, context->fxaa.resolution, resolution, SHADER_UNIFORM_VEC2);
}

int main(void) {
	// Global context
	static Context context = {0};

	// Initialization
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED | FLAG_MSAA_4X_HINT);
	InitWindow(0, 0, "Inkpad "VERSION);
	SetWindowMinSize(640, 480);
	SetTargetFPS(120);
	SetExitKey(0);

#ifdef DEBUG
	TraceLog(LOG_INFO, "HOME DIRECTORY: %s", INKPAD_HOME);
	TraceLog(LOG_INFO, "Global context structure size: %d", sizeof(Context));
#else
	SetTraceLogLevel(LOG_NONE); 
#endif

	// Loading assets and configuration
	global_font = LoadFontFromMemory(".ttf", INKPAD_FILE_DATA_Inter_SemiBold_ttf, INKPAD_FILE_SIZE_Inter_SemiBold_ttf, 90, NULL, 256);
	GenTextureMipmaps(&global_font.texture);
	SetTextureFilter(global_font.texture, TEXTURE_FILTER_BILINEAR);
	
	inkpad_context_init(&context);
	
	// Window
	while (!WindowShouldClose()) {
		BeginDrawing();
			bool _continue = inkpad_main(&context);
			if (!_continue) break;
		EndDrawing();
	}

	CloseWindow();
	return 0;
}
