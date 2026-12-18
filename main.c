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

#define BORDER_THICKNESS DISPLAY_HEIGHT/120.0f

static Color COLOR_BG = {255,255,255,255};
static Color COLOR_FG = {128,128,128,255};
static Color COLOR_HL = ORANGE;

#define MAX_LAYERS 256
#define MAX_ELEMENTS 256

typedef struct{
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

void DrawLayerEditor(const Layer *layer, Rectangle layerEditorRec, float scale){
    for (int i = 0; i < layer->elementCount; i++) {
        const Element *el = &layer->elements[i];
        Rectangle rec = {layerEditorRec.x+layerEditorRec.width/2.0f+el->pos[0]*scale-el->dim[0]*scale*0.5f,
                        layerEditorRec.y+layerEditorRec.height/2.0f+el->pos[1]*scale-el->dim[1]*scale*0.5f,
                        el->dim[0]*scale,
                        el->dim[1]*scale
        };
        // DrawRectangle(layerEditorRec.x+layerEditorRec.width/2.0f+el->pos[0], layerEditorRec.y+layerEditorRec.height/2.0f+el->pos[1], el->dim[0]*100.0f, el->dim[2]*100.0f, COLOR_FG);
        DrawRectanglePro(rec, Vector2Zero() , el->rot[3]*DEG2RAD, COLOR_FG);
    }
}

void DrawLayer(const Layer *layer){
    for (int i = 0; i < layer->elementCount; i++) {
        const Element *el = &layer->elements[i];

        rlPushMatrix();

            rlTranslatef(el->pos[0], el->pos[2], el->pos[1]);

            rlRotatef(el->rot[0], 1.0f, 0.0f, 0.0f);
            rlRotatef(el->rot[1], 0.0f, 0.0f, 1.0f);
            rlRotatef(el->rot[2], 0.0f, 1.0f, 0.0f);

            rlScalef(el->dim[0], el->dim[2], el->dim[1]);

            DrawCube((Vector3){0, 0, 0},
                          1.0f, 1.0f, 1.0f,
                          COLOR_FG);
            DrawCubeWires((Vector3){0, 0, 0},
                          1.0f, 1.0f, 1.0f,
                          COLOR_HL);

        rlPopMatrix();
    }
}

void DrawStack(const Stack *stack){
    int i;

    for(i = 0; i < stack->layerCount; i++){
        DrawLayer(&(stack->layers[i]));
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
            fprintf(fp, "elem %d %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g %.6g\n",
                    e,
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
        float dim[3], pos[3], rot[3] = { 0.0f, 0.0f, 0.0f };
        int parsed = sscanf(line, "elem %d %f %f %f %f %f %f %f %f %f",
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
            memcpy(el->dim, dim, sizeof(dim));
            memcpy(el->pos, pos, sizeof(pos));
            memcpy(el->rot, rot, sizeof(rot));
        }
    }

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

    camera.position = (Vector3){20.0f, 20.0f, 20.0f};
    camera.target = (Vector3){ 0.0f, 2.5f, 0.0f };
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
    
    Font font = LoadFontEx("src/fonts/JetBrainsMono/JetBrainsMono-Bold.ttf", FONT_PIXELS, 0, 250);
    float fontSize = font.baseSize;//DISPLAY_HEIGHT/20;
    
    GuiSetFont(font);
    GuiSetStyle(DEFAULT, TEXT_SIZE, GuiGetFont().baseSize);

    float MARGIN = 18*(screenHeight/768.0f);
    
    Vector2 viewSize = {(WINDOW_WIDTH-MARGIN*3)*0.5, WINDOW_HEIGHT*0.5};
    Rectangle viewRectangle = {screenWidth/2-viewSize.x/2, screenHeight/2-viewSize.y/2, viewSize.x, viewSize.y};
    Vector2 viewPos = { MARGIN, MARGIN};

    Vector2 layerEditorSize = {(WINDOW_WIDTH-MARGIN*3)*0.5, WINDOW_HEIGHT*0.5};
    Rectangle layerEditorRectangle = {screenWidth/2-layerEditorSize.x/2, screenHeight/2-layerEditorSize.y/2, layerEditorSize.x, layerEditorSize.y};
    Vector2 layerEditorPos = { screenWidth-layerEditorSize.x-MARGIN, MARGIN};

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
                    DrawStack(stackTest);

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

            if(stackTest)
                DrawLayerEditor(&(stackTest->layers[0]), layerEditorBorderRectangle,50.0f);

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
        EndDrawing();

    }

    free(stackTest);

    UnloadShader(shader);

    return EXIT_SUCCESS;
}

