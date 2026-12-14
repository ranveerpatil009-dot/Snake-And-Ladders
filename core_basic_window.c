#include "raylib.h"

int main(void)
{
    InitWindow(1920, 1080, "Hello raylib");
    SetTargetFPS(60);

    while (!WindowShouldClose())      // runs until you close the window or press ESC
    {
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("Hello, Snake and Ladder!", 200, 380, 30, DARKBLUE);
        EndDrawing();
    }

    CloseWindow();
    return 0;

}