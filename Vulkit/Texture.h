#pragma once
#include "Image.h"
#include <utility>
#include <variant>

class Texture {
public:
    Texture(Image&& image, vk::raii::ImageView&& imageView, vk::raii::Sampler&& sampler)
        : image(std::move(image)),
          imageView(std::move(imageView)),
          sampler(std::move(sampler))
    {
    }

    Texture(vk::Image borrowedImage, vk::raii::ImageView&& imageView)
        : image(borrowedImage), imageView(std::move(imageView))
    {
    }

    Texture(Texture&&) noexcept = default;
    Texture& operator=(Texture&&) = delete;

    vk::Image GetImage() const
    {
        if (const auto* ownedImage = std::get_if<Image>(&image))
        {
            return ownedImage->getImage();
        }
        return std::get<vk::Image>(image);
    }
    vk::ImageView GetImageView() const { return *imageView; }
    vk::Sampler GetSampler() const { return *sampler; }

private:
    std::variant<Image, vk::Image> image;
    vk::raii::ImageView imageView;
    vk::raii::Sampler sampler = nullptr;
};
