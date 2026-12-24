#include <raylib.h>
#include <raymath.h>
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

// --------------- PORQUERIAS PARA WINDOWS ---------------

#if defined(_WIN32)
// To avoid conflicting windows.h symbols with raylib, some flags are defined
// WARNING: Those flags avoid inclusion of some Win32 headers that could be required
// by user at some point and won't be included...
//-------------------------------------------------------------------------------------

// If defined, the following flags inhibit definition of the indicated items.
#define NOGDICAPMASKS     // CC_*, LC_*, PC_*, CP_*, TC_*, RC_
#define NOVIRTUALKEYCODES // VK_*
#define NOWINMESSAGES     // WM_*, EM_*, LB_*, CB_*
#define NOWINSTYLES       // WS_*, CS_*, ES_*, LBS_*, SBS_*, CBS_*
#define NOSYSMETRICS      // SM_*
#define NOMENUS           // MF_*
#define NOICONS           // IDI_*
#define NOKEYSTATES       // MK_*
#define NOSYSCOMMANDS     // SC_*
#define NORASTEROPS       // Binary and Tertiary raster ops
#define NOSHOWWINDOW      // SW_*
#define OEMRESOURCE       // OEM Resource values
#define NOATOM            // Atom Manager routines
#define NOCLIPBOARD       // Clipboard routines
#define NOCOLOR           // Screen colors
#define NOCTLMGR          // Control and Dialog routines
#define NODRAWTEXT        // DrawText() and DT_*
#define NOGDI             // All GDI defines and routines
#define NOKERNEL          // All KERNEL defines and routines
#define NOUSER            // All USER defines and routines
//#define NONLS             // All NLS defines and routines
#define NOMB              // MB_* and MessageBox()
#define NOMEMMGR          // GMEM_*, LMEM_*, GHND, LHND, associated routines
#define NOMETAFILE        // typedef METAFILEPICT
#define NOMINMAX          // Macros min(a,b) and max(a,b)
#define NOMSG             // typedef MSG and associated routines
#define NOOPENFILE        // OpenFile(), OemToAnsi, AnsiToOem, and OF_*
#define NOSCROLL          // SB_* and scrolling routines
#define NOSERVICE         // All Service Controller routines, SERVICE_ equates, etc.
#define NOSOUND           // Sound driver routines
#define NOTEXTMETRIC      // typedef TEXTMETRIC and associated routines
#define NOWH              // SetWindowsHook and WH_*
#define NOWINOFFSETS      // GWL_*, GCL_*, associated routines
#define NOCOMM            // COMM driver routines
#define NOKANJI           // Kanji support stuff.
#define NOHELP            // Help engine interface.
#define NOPROFILER        // Profiler interface.
#define NODEFERWINDOWPOS  // DeferWindowPos routines
#define NOMCX             // Modem Configuration Extensions

// Type required before windows.h inclusion
typedef struct tagMSG *LPMSG;

#include <winsock2.h>
#include <windows.h>

// Type required by some unused function...
typedef struct tagBITMAPINFOHEADER {
  DWORD biSize;
  LONG  biWidth;
  LONG  biHeight;
  WORD  biPlanes;
  WORD  biBitCount;
  DWORD biCompression;
  DWORD biSizeImage;
  LONG  biXPelsPerMeter;
  LONG  biYPelsPerMeter;
  DWORD biClrUsed;
  DWORD biClrImportant;
} BITMAPINFOHEADER, *PBITMAPINFOHEADER;

#include <objbase.h>
#include <mmreg.h>
#include <mmsystem.h>

// Some required types defined for MSVC/TinyC compiler
#if defined(_MSC_VER) || defined(__TINYC__)
    #include "propidl.h"
#endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <rlgl.h>

// graphics config
#define GLSL_VERSION 330
#define TARGET_FPS 30

#define CAMERA_FOV 65

#define DISPLAY_WIDTH 1366
#define DISPLAY_HEIGHT 768

#define MARGIN 18*(DISPLAY_HEIGHT/768.0f)

#define BORDER_THICKNESS DISPLAY_HEIGHT/120.0f

static Color COLOR_BG = {255,255,255,255};
static Color COLOR_FG = {128,128,128,255};
static Color COLOR_HL = ORANGE;

Font font;

#define MAX_LAYERS 256
#define MAX_ELEMENTS 256

typedef struct{
    int id;
    float dim[3];
    float pos[3];
    float rot[3];
}Element;

typedef struct{
    int elementCount;
    Element elements[MAX_ELEMENTS];
}Layer;

typedef struct{
    int layerCount;
    Layer layers[MAX_LAYERS];
}Stack;

#include <errno.h>

typedef struct {
    int activeLayer;
    int activeElement;
    int lastLayer;
    int lastElement;
    int editMode[6];      // 0..2 = pos X/Y/Z, 3..5 = rot X/Y/Z
    char textBuf[6][32];
    int hasSelection;
} StackEditorState;

static Matrix ElementEditorMatrix(const Element *el, Rectangle editorRec, float scale, float rotSign, float ySign) {
    float cx = editorRec.x + editorRec.width * 0.5f;
    float cy = editorRec.y + editorRec.height * 0.5f;

    Matrix m = MatrixIdentity();
    m = MatrixMultiply(m, MatrixTranslate(cx + el->pos[0] * scale, cy + el->pos[1] * scale * ySign, 0.0f));
    m = MatrixMultiply(m, MatrixRotateZ(el->rot[2] * rotSign * DEG2RAD));
    return m;
}

void DrawLayerEditor(const Layer *layer, Rectangle layerEditorRec, float scale) {
    const float cx0 = layerEditorRec.x + layerEditorRec.width * 0.5f;
    const float cy0 = layerEditorRec.y + layerEditorRec.height * 0.5f;

    // Flip if your 3D view is mirrored relative to screen X/Y
    const float ySign   = 1.0f;
    const float rotSign = -1.0f; // try 1.0f if 90 deg is mirrored the other way

    BeginScissorMode((int)layerEditorRec.x, (int)layerEditorRec.y,
                     (int)layerEditorRec.width, (int)layerEditorRec.height);

    for (int i = 0; i < layer->elementCount; i++) {
        const Element *el = &layer->elements[i];

        float x = cx0 + el->pos[0] * scale;
        float y = cy0 + el->pos[1] * scale * ySign;
        float w = el->dim[0] * scale;
        float h = el->dim[1] * scale;
        float rad = el->rot[2] * rotSign * DEG2RAD;
        float c = cosf(rad);
        float s = sinf(rad);

        // Local corners around (0, 0)
        float hx = w * 0.5f;
        float hy = h * 0.5f;
        Vector2 local[4] = {
            { -hx, -hy },
            {  hx, -hy },
            {  hx,  hy },
            { -hx,  hy },
        };

        Vector2 pts[4];
        for (int k = 0; k < 4; k++) {
            pts[k].x = x + local[k].x * c - local[k].y * s;
            pts[k].y = y + local[k].x * s + local[k].y * c;
        }

        // Two triangles with consistent CCW order (no backface-cull surprises)
        DrawTriangle(pts[0], pts[2], pts[1], COLOR_FG);
        DrawTriangle(pts[0], pts[3], pts[2], COLOR_FG);

        for (int k = 0; k < 4; k++) {
            DrawLineV(pts[k], pts[(k + 1) % 4], COLOR_HL);
        }

        const char *label = TextFormat("%d", el->id);
        Vector2 textSize = MeasureTextEx(font, label, (float)font.baseSize, 1.0f);
        Vector2 lblPos = {
            x - textSize.x * 0.5f,
            y - textSize.y * 0.5f
        };
        DrawTextEx(font, label, lblPos, (float)font.baseSize, 1.0f, BLACK);
    }

    EndScissorMode();
}

void DrawLayer(const Layer *layer, float scale){
    for (int i = 0; i < layer->elementCount; i++) {
        const Element *el = &layer->elements[i];

        rlPushMatrix();

            rlTranslatef(el->pos[0]*scale, el->pos[2]*scale, el->pos[1]*scale);

            rlRotatef(el->rot[0], 1.0f, 0.0f, 0.0f);
            rlRotatef(el->rot[1], 0.0f, 0.0f, 1.0f);
            rlRotatef(el->rot[2], 0.0f, 1.0f, 0.0f);

            rlScalef(el->dim[0]*scale, el->dim[2]*scale, el->dim[1]*scale);

            DrawCube((Vector3){0, 0, 0},
                          1.0f, 1.0f, 1.0f,
                          COLOR_FG);
            DrawCubeWires((Vector3){0, 0, 0},
                          1.0f, 1.0f, 1.0f,
                          COLOR_HL);

        rlPopMatrix();
    }
}

void DrawStack(const Stack *stack, float scale){
    int i;

    for(i = 0; i < stack->layerCount; i++){
        DrawLayer(&(stack->layers[i]), scale);
    }
}

static void ClampEditorSelection(const Stack *stack, StackEditorState *state) {
    if (!stack || !state) return;

    if (stack->layerCount <= 0) {
        state->activeLayer = 0;
        state->activeElement = 0;
        return;
    }

    if (state->activeLayer < 0) state->activeLayer = 0;
    if (state->activeLayer >= stack->layerCount) state->activeLayer = stack->layerCount - 1;

    const Layer *layer = &stack->layers[state->activeLayer];
    if (layer->elementCount <= 0) {
        state->activeElement = 0;
        return;
    }

    if (state->activeElement < 0) state->activeElement = 0;
    if (state->activeElement >= layer->elementCount) state->activeElement = layer->elementCount - 1;
}

static void SyncEditorBuffers(const Stack *stack, StackEditorState *state) {
    if (!stack || !state || stack->layerCount <= 0) return;

    const Layer *layer = &stack->layers[state->activeLayer];
    if (layer->elementCount <= 0) return;

    const Element *el = &layer->elements[state->activeElement];
    for (int i = 0; i < 3; i++) {
        snprintf(state->textBuf[i], sizeof(state->textBuf[i]), "%.3f", el->pos[i]);
        snprintf(state->textBuf[3 + i], sizeof(state->textBuf[3 + i]), "%.3f", el->rot[i]);
    }
    state->lastLayer = state->activeLayer;
    state->lastElement = state->activeElement;
    state->hasSelection = 1;
}

static void DrawFloatTextBox(Rectangle bounds, float *value, char *buf, int bufSize, int *editMode) {
    int prevEdit = *editMode;

    if (GuiTextBox(bounds, buf, bufSize, *editMode != 0)) {
        *editMode = !(*editMode);
    }

    // Commit when toggling out of edit mode (Enter or click toggle)
    if (prevEdit && !(*editMode)) {
        char *end = NULL;
        errno = 0;
        float parsed = strtof(buf, &end);
        if (end != buf && errno == 0) {
            *value = parsed;
        }
        snprintf(buf, (size_t)bufSize, "%.3f", *value);
    }
}

void DrawStackInspectorGUI(Stack *stack, StackEditorState *state, Rectangle panel) {
    if (!stack || !state) return;

    ClampEditorSelection(stack, state);

    // Refresh text buffers whenever the selection changes or after LoadStack
    if (!state->hasSelection ||
        state->lastLayer != state->activeLayer ||
        state->lastElement != state->activeElement) {
        for (int k = 0; k < 6; k++) state->editMode[k] = 0;
        SyncEditorBuffers(stack, state);
    }

    GuiGroupBox(panel, "Stack Inspector");

    const float pad = 12.0f;
    const float rowH = 26.0f;
    const float gap = 8.0f;
    float x = panel.x + pad;
    float y = panel.y + pad + 10.0f;
    float w = panel.width - pad * 2.0f;

    int maxLayer = (stack->layerCount > 0) ? (stack->layerCount - 1) : 0;
    GuiLabel((Rectangle){ x, y, 110, rowH }, TextFormat("Layer (0..%d)", maxLayer));
    if (GuiSpinner((Rectangle){ x + 120, y, w - 120, rowH }, NULL, &state->activeLayer, 0, maxLayer, false)) {
        ClampEditorSelection(stack, state);
    }
    y += rowH + gap;

    Layer *layer = (stack->layerCount > 0) ? &stack->layers[state->activeLayer] : NULL;
    int maxElem = (layer && layer->elementCount > 0) ? (layer->elementCount - 1) : 0;

    GuiLabel((Rectangle){ x, y, 110, rowH }, TextFormat("Element (0..%d)", maxElem));
    if (GuiSpinner((Rectangle){ x + 120, y, w - 120, rowH }, NULL, &state->activeElement, 0, maxElem, false)) {
        ClampEditorSelection(stack, state);
    }
    y += rowH + gap + 4.0f;

    if (!layer || layer->elementCount <= 0) {
        GuiLabel((Rectangle){ x, y, w, rowH }, "No elements in this layer.");
        return;
    }

    Element *el = &layer->elements[state->activeElement];
    GuiLabel((Rectangle){ x, y, w, rowH },
             TextFormat("ID: %d   Dim: %.2f x %.2f x %.2f",
                        el->id, el->dim[0], el->dim[1], el->dim[2]));
    y += rowH + gap;

    const char *posLabels[3] = { "Pos X", "Pos Y", "Pos Z" };
    for (int i = 0; i < 3; i++) {
        GuiLabel((Rectangle){ x, y, 70, rowH }, posLabels[i]);
        DrawFloatTextBox((Rectangle){ x + 76, y, w - 76, rowH },
                         &el->pos[i],
                         state->textBuf[i],
                         (int)sizeof(state->textBuf[i]),
                         &state->editMode[i]);
        y += rowH + gap;
    }

    y += 4.0f;
    const char *rotLabels[3] = { "Rot X", "Rot Y", "Rot Z" };
    for (int i = 0; i < 3; i++) {
        GuiLabel((Rectangle){ x, y, 70, rowH }, rotLabels[i]);
        DrawFloatTextBox((Rectangle){ x + 76, y, w - 76, rowH },
                         &el->rot[i],
                         state->textBuf[3 + i],
                         (int)sizeof(state->textBuf[3 + i]),
                         &state->editMode[3 + i]);
        y += rowH + gap;
    }
}

int SaveStack(const char *path, const Stack *stack) {
    FILE *fp = fopen(path, "w");
    if (!fp) {
        perror("fopen");
        return -1;
    }

    fprintf(fp, "layerCount %d\n", stack->layerCount);

    for (int c = 0; c < stack->layerCount; c++) {
        const Layer *layer = &stack->layers[c];
        fprintf(fp, "layer %d %d\n", c, layer->elementCount);

        for (int e = 0; e < layer->elementCount; e++) {
            const Element *el = &layer->elements[e];
            fprintf(fp, "elem %d %d %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g\n",
                    e,
                    el->id,
                    el->dim[0], el->dim[1], el->dim[2],
                    el->pos[0], el->pos[1], el->pos[2],
                    el->rot[0], el->rot[1], el->rot[2]);
        }
    }

    fclose(fp);
    return 0;
}

int LoadStack(const char *path, Stack *stack) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        perror("fopen");
        return -1;
    }

    memset(stack, 0, sizeof(*stack));

    char line[256];
    int currentLayer = -1;

    while (fgets(line, sizeof(line), fp)) {
        int layerCount = 0;
        if (sscanf(line, "layerCount %d", &layerCount) == 1) {
            if (layerCount < 0 || layerCount > MAX_LAYERS) {
                fclose(fp);
                return -2;
            }
            stack->layerCount = layerCount;
            continue;
        }

        int layerIdx = 0;
        int elementCount = 0;
        if (sscanf(line, "layer %d %d", &layerIdx, &elementCount) == 2) {
            if (layerIdx < 0 || layerIdx >= MAX_LAYERS ||
                elementCount < 0 || elementCount > MAX_ELEMENTS) {
                fclose(fp);
                return -3;
            }
            currentLayer = layerIdx;
            stack->layers[currentLayer].elementCount = elementCount;
            continue;
        }

        int elementIdx = 0;
        int id = 0;
        float dim[3] = {0}, pos[3] = {0}, rot[3] = {0};

        int parsed = sscanf(line, "elem %d %d %f %f %f %f %f %f %f %f %f",
                            &elementIdx, &id,
                            &dim[0], &dim[1], &dim[2],
                            &pos[0], &pos[1], &pos[2],
                            &rot[0], &rot[1], &rot[2]);
        if (parsed == 11 || parsed == 8) {
            if (currentLayer < 0 || elementIdx < 0 || elementIdx >= MAX_ELEMENTS) {
                fclose(fp);
                return -4;
            }
            Element *el = &stack->layers[currentLayer].elements[elementIdx];
            el->id = id;
            memcpy(el->dim, dim, sizeof(dim));
            memcpy(el->pos, pos, sizeof(pos));
            memcpy(el->rot, rot, sizeof(rot));
            continue;
        }

        // Legacy fallback without ID
        memset(rot, 0, sizeof(rot));
        parsed = sscanf(line, "elem %d %f %f %f %f %f %f %f %f %f",
                        &elementIdx,
                        &dim[0], &dim[1], &dim[2],
                        &pos[0], &pos[1], &pos[2],
                        &rot[0], &rot[1], &rot[2]);
        if (parsed == 10 || parsed == 7) {
            if (currentLayer < 0 || elementIdx < 0 || elementIdx >= MAX_ELEMENTS) {
                fclose(fp);
                return -4;
            }
            Element *el = &stack->layers[currentLayer].elements[elementIdx];
            el->id = elementIdx;
            memcpy(el->dim, dim, sizeof(dim));
            memcpy(el->pos, pos, sizeof(pos));
            memcpy(el->rot, rot, sizeof(rot));
        }
    }

    fclose(fp);
    return 0;
}

int ExportStackToKRL(const char *path, const Stack *stack) {
    if (!path || !stack) return -1;

    FILE *fp = fopen(path, "w");
    if (!fp) {
        perror("fopen");
        return -1;
    }

    fprintf(fp, "DEF stack (ID:IN, offset:IN)\n");
    fprintf(fp, "   DECL INT ID\n");
    fprintf(fp, "   DECL FRAME offset\n\n");
    fprintf(fp, "   place(ID, offset)\n");
    fprintf(fp, "END\n\n");

    fprintf(fp, "DEF place(ID:IN, offset:IN)\n");
    fprintf(fp, "   DECL INT ID\n");
    fprintf(fp, "   DECL FRAME offset\n\n");
    fprintf(fp, "   SWITCH ID\n");

    for (int l = 0; l < stack->layerCount; l++) {
        const Layer *layer = &stack->layers[l];

        for (int e = 0; e < layer->elementCount; e++) {
            const Element *el = &layer->elements[e];

            fprintf(fp, "      CASE %d\n\n", el->id);
            fprintf(fp, "      posPlace = offset : {X %.3f, Y %.3f, Z %.3f, A %.3f, B %.3f, C -180.000}\n\n",
                    el->pos[0], el->pos[1], el->pos[2],
                    el->rot[2], el->rot[1]);

            fprintf(fp, "      ; approach\n");
            fprintf(fp, "      PTP posPlace : {X 0, Y -100, Z -200, A 0, B 0, C 0} C_PTP\n");
            fprintf(fp, "      PTP posPlace : {X 0, Y 0, Z -100, A 0, B 0, C 0} C_PTP\n\n");

            fprintf(fp, "      ; place\n");
            fprintf(fp, "      LIN posPlace\n\n");

            fprintf(fp, "      ; depart\n");
            fprintf(fp, "      LIN posPlace : {X 0, Y 0, Z -100, A 0, B 0, C 0}\n");
            fprintf(fp, "      PTP posPlace : {X 0, Y 0, Z -200, A 0, B 0, C 0} C_PTP\n");
        }
    }

    fprintf(fp, "      DEFAULT\n");
    fprintf(fp, "         ;nada\n");
    fprintf(fp, "   ENDSWITCH\n");
    fprintf(fp, "END\n");

    fclose(fp);
    return 0;
}

int main(void)
{

    Stack *stackTest = calloc(1, sizeof(*stackTest));
    if (!stackTest) {
        fprintf(stderr, "calloc failed\n");
        return EXIT_FAILURE;
    }

    int WINDOW_WIDTH = 800;
    int WINDOW_HEIGHT = 800;

    const int screenWidth = WINDOW_WIDTH;
    const int screenHeight = WINDOW_HEIGHT;

    Camera3D camera;

    camera.position = (Vector3){5.0f, 5.0f, 5.0f};
    camera.target = (Vector3){ 0.0f, 1.5f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = CAMERA_FOV;
    camera.projection = CAMERA_PERSPECTIVE;
    
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH,WINDOW_HEIGHT,"bbb");
    SetTargetFPS(TARGET_FPS);

    RenderTexture2D backgroundTexture = LoadRenderTexture(screenWidth, screenHeight);
    RenderTexture2D modelTexture = LoadRenderTexture(screenWidth, screenHeight);
    RenderTexture2D foregroundTexture = LoadRenderTexture(screenWidth, screenHeight);
    RenderTexture2D shaderTexture = LoadRenderTexture(screenWidth, screenHeight);

    Shader shader = LoadShader("src/shaders/base.vs", "src/shaders/lighting.fs");

    float FONT_PIXELS = 24;
    
    font = LoadFontEx("src/fonts/JetBrainsMono/JetBrainsMono-Bold.ttf", FONT_PIXELS, 0, 250);
    float fontSize = font.baseSize;//DISPLAY_HEIGHT/20;
    
    GuiSetFont(font);
    GuiSetStyle(DEFAULT, TEXT_SIZE, GuiGetFont().baseSize);
    
    Vector2 viewSize = {(WINDOW_WIDTH-MARGIN*3)*0.5, WINDOW_HEIGHT*0.5};
    Rectangle viewRectangle = {screenWidth/2-viewSize.x/2, screenHeight/2-viewSize.y/2, viewSize.x, viewSize.y};
    Vector2 viewPos = { MARGIN, MARGIN};

    Vector2 layerEditorSize = {(WINDOW_WIDTH-MARGIN*3)*0.5, WINDOW_HEIGHT*0.5};
    Rectangle layerEditorRectangle = {screenWidth/2-layerEditorSize.x/2, screenHeight/2-layerEditorSize.y/2, layerEditorSize.x, layerEditorSize.y};
    Vector2 layerEditorPos = { screenWidth-layerEditorSize.x-MARGIN, MARGIN};

    StackEditorState editorState = {0};

    Rectangle inspectorPanel = {
        layerEditorPos.x,
        layerEditorPos.y + layerEditorSize.y + MARGIN,
        layerEditorSize.x,
        350.0f
    };

    while (!WindowShouldClose())
    {
        UpdateCamera(&camera, CAMERA_ORBITAL);

         BeginTextureMode(backgroundTexture);
            ClearBackground(COLOR_BG);
            BeginMode3D(camera);
                
            EndMode3D();
        EndTextureMode();

        BeginTextureMode(modelTexture);
            //ClearBackground((Color){0,0,0,0});
            ClearBackground(COLOR_BG);
            BeginMode3D(camera);
                
            EndMode3D();
        EndTextureMode();

        BeginTextureMode(foregroundTexture);
            ClearBackground((Color){0,0,0,0});
            BeginMode3D(camera);
                DrawGrid(20,4.0f);
                // DrawCylinderEx(Vector3Zero(), (Vector3){0.0f, 5.0f, 0.0f}, 1.0f, 1.0f, 10, COLOR_HL);
                
                if(stackTest)
                    DrawStack(stackTest, 0.001f);

            EndMode3D();
        EndTextureMode();
        
        BeginTextureMode(shaderTexture);
            DrawTexture(backgroundTexture.texture,0,0,WHITE);
            BeginShaderMode(shader);
                
            EndShaderMode();
            DrawTexture(foregroundTexture.texture,0,0,WHITE);
        EndTextureMode();

        BeginDrawing();
            ClearBackground(COLOR_BG);
            
            DrawTextureRec(shaderTexture.texture, viewRectangle, viewPos, WHITE);
            Rectangle viewBorderRectangle = {viewPos.x, viewPos.y, viewSize.x, viewSize.y};
            DrawRectangleLinesEx(viewBorderRectangle,BORDER_THICKNESS,COLOR_FG);

            Rectangle layerEditorBorderRectangle = {layerEditorPos.x, layerEditorPos.y, layerEditorSize.x, layerEditorSize.y};
            DrawRectangleLinesEx(layerEditorBorderRectangle,BORDER_THICKNESS,COLOR_FG);

            DrawStackInspectorGUI(stackTest, &editorState, inspectorPanel);

            if(stackTest)
                DrawLayerEditor(&(stackTest->layers[editorState.activeLayer]), layerEditorBorderRectangle,0.2f);

            if (GuiButton((Rectangle){ MARGIN, viewPos.y+viewSize.y+MARGIN, 100, 28 }, "Save")) {
                if (stackTest) {
                    if (SaveStack("stack.pal", stackTest) == 0) {
                        fprintf(stdout, "stack saving successful\n");
                    } else {
                        fprintf(stderr, "stack saving failed\n");
                    }
                }
            }

            if (GuiButton((Rectangle){ MARGIN*2+100, viewPos.y+viewSize.y+MARGIN, 100, 28 }, "Load")) {
                if (stackTest) {
                    if (LoadStack("stack.pal", stackTest) == 0) {
                        fprintf(stdout, "stack loading successful\n");
                    } else {
                        fprintf(stderr, "stack loading failed\n");
                    }
                }
            }

            if (GuiButton((Rectangle){ MARGIN * 3 + 200, viewPos.y + viewSize.y + MARGIN, 120, 28 }, "Export KRL")) {
                if (stackTest) {
                    if (ExportStackToKRL("stack.src", stackTest) == 0) {
                        fprintf(stdout, "KRL export successful\n");
                    } else {
                        fprintf(stderr, "KRL export failed\n");
                    }
                }
            }
        EndDrawing();

    }

    free(stackTest);

    UnloadShader(shader);

    return EXIT_SUCCESS;
}

