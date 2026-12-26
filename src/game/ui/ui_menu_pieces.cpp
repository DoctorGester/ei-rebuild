// The pictures the menu windows show (ui_menu_pieces.h): a save's, a mod's.
#include "game/ui/ui_menu_pieces.h"

#include "engine/models/texture.h"
#include "game/world/world.h"
#include "render/render.h"

Texture* PictureTexture(const save_picture::Picture& picture) {
    if (picture.Empty()) return nullptr;
    Texture* texture = g_clientWorld.textureManager->NewTexture(picture.width, picture.height, TextureKind::Blank565);
    if (!texture) return nullptr;
    texture->AddRef();
    const render::TextureImage image{picture.rgba.data(), static_cast<std::uint32_t>(picture.rgba.size()), picture.width,
                                     picture.height, render::ImageLayout::Rgba};
    render::DrawIntoTexture(texture->surface, &image, 0, 0, picture.width, picture.height);
    return texture;
}

void ShowTexture(UiMesh* sprite, Texture* texture) {
    const float du = 0.5f / static_cast<float>(texture->width), dv = 0.5f / static_cast<float>(texture->height);
    sprite->texCoords = {{du, -dv}, {du, 1.0f - dv}, {1.0f + du, -dv}, {1.0f + du, 1.0f - dv}};
    sprite->RefreshBuffers();
    sprite->texture = texture;
    sprite->visible = true;
}
