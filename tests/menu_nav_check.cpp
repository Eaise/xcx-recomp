// tests/menu_nav_test.py: a button of the pad, then a key of the keyboard, in a window like the F1 menu's. Dear ImGui's
// asserts are on, as in the game.
#include <stdio.h>
#include "ui/menu_nav.h"

static int focused;

static void frames(int n) {
    while (n--) {
        ImGui::NewFrame();
        ImGui::SetNextWindowSize(ImVec2(900, 600));
        ImGui::Begin("##menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        for (int i = 0; i < 6; i++) {
            ImGui::PushID(i);
            ImGui::Button("row");
            if (ImGui::IsItemFocused()) focused = i;
            ImGui::PopID();
        }
        ImGui::End();
        ImGui::Render();
    }
}

static void press(ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true), frames(4);
    ImGui::GetIO().AddKeyEvent(key, false), frames(4);
}

int main(void) {
    ImGui::CreateContext();
    menu_nav_setup();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1280, 720), io.DeltaTime = 1 / 60.0f, io.IniFilename = nullptr;
    unsigned char *px;
    int w, h;
    io.Fonts->GetTexDataAsRGBA32(&px, &w, &h);
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    frames(5);
    static const ImGuiKey pad[] = {ImGuiKey_GamepadFaceLeft, ImGuiKey_GamepadFaceUp, ImGuiKey_GamepadFaceDown};
    static const ImGuiKey keys[] = {ImGuiKey_DownArrow, ImGuiKey_Enter, ImGuiKey_Space, ImGuiKey_Escape};
    for (ImGuiKey p : pad)
        for (ImGuiKey k : keys) press(p), press(ImGuiKey_GamepadDpadDown), press(k);
    // the key held as the button goes down, the button held as the key does, and the menu shut and opened in between
    // (menu.cpp lets go of every key then)
    io.AddKeyEvent(ImGuiKey_DownArrow, true), frames(4), press(ImGuiKey_GamepadFaceLeft);
    io.AddKeyEvent(ImGuiKey_DownArrow, false), frames(4);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, true), frames(4), press(ImGuiKey_DownArrow);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, false), frames(4);
    press(ImGuiKey_GamepadFaceLeft), io.ClearInputKeys(), frames(4), press(ImGuiKey_Enter);
    // and the cursor still goes where the keyboard says
    press(ImGuiKey_GamepadFaceLeft), press(ImGuiKey_UpArrow);
    const int from = focused;
    press(ImGuiKey_GamepadFaceLeft), press(from < 5 ? ImGuiKey_DownArrow : ImGuiKey_UpArrow);
    if (focused == from) return printf("the cursor stayed on row %d\n", from), 1;
    ImGui::DestroyContext();
    return printf("ok\n"), 0;
}
