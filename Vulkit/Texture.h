#pragma once
#include "Image.h"
#include <utility>

class Texture {
public:
    Texture(Image&& image, vk::raii::ImageView&& imageView, vk::raii::Sampler&& sampler)
        : image(std::move(image)),
          imageView(std::move(imageView)),
          sampler(std::move(sampler))
    {
    }

    vk::Image GetImage() const { return image.getImage(); }
    vk::ImageView GetImageView() const { return *imageView; }
    vk::Sampler GetSampler() const { return *sampler; }

private:
    Image image;
    vk::raii::ImageView imageView;
    vk::raii::Sampler sampler;
};
