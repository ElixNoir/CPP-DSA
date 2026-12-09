#pragma once

#include "../../Algorithms/Math/Aggregation.hpp"
#include "../../Algorithms/Math/Math.hpp"
#include "Vector3.hpp"

namespace DSA {

	template <typename T>
		requires std::is_arithmetic_v<T>
	struct Bounds3 {

		using Self = Bounds3;
		using Vertex = Vector3<T>;

#pragma region Properties

		Vertex minimums;
		Vertex maximums;

#pragma endregion

#pragma region Methods

#pragma region Checks

		[[nodiscard]] constexpr bool contains(const Vertex& point) const noexcept {
			return point.x >= minimums.x && point.x <= maximums.x
				&& point.y >= minimums.y && point.y <= maximums.y
				&& point.z >= minimums.z && point.z <= maximums.z;
		}

		[[nodiscard]] constexpr bool intersects(const Self& other) const noexcept {
			return minimums.x <= other.maximums.x && maximums.x >= other.minimums.x
				&& minimums.y <= other.maximums.y && maximums.y >= other.minimums.y
				&& minimums.z <= other.maximums.z && maximums.z >= other.minimums.z;
		}

		[[nodiscard]] constexpr bool overlaps(const Self& other) const noexcept {
			return minimums.x < other.maximums.x && maximums.x > other.minimums.x
				&& minimums.y < other.maximums.y && maximums.y > other.minimums.y
				&& minimums.z < other.maximums.z && maximums.z > other.minimums.z;
		}

#pragma endregion

#pragma region Dimensions

		[[nodiscard]] constexpr Vertex center() const noexcept {
			return (minimums + maximums) / T(2);
		}

		[[nodiscard]] constexpr Vertex dimensions() const noexcept {
			return maximums - minimums;
		}

		[[nodiscard]] constexpr Vertex width() const noexcept {
			return (maximums.x - minimums.x);
		}

		[[nodiscard]] constexpr Vertex height() const noexcept {
			return (maximums.y - minimums.y);
		}

		[[nodiscard]] constexpr Vertex length() const noexcept {
			return (maximums.z - minimums.z);
		}

		[[nodiscard]] constexpr T surface_area() const noexcept {
			const T dx = Algorithms::Aggregation::maximum(T(0), maximums.x - minimums.x);
			const T dy = Algorithms::Aggregation::maximum(T(0), maximums.y - minimums.y);
			const T dz = Algorithms::Aggregation::maximum(T(0), maximums.z - minimums.z);
			return T(2) * (dx * dy + dy * dz + dz * dx);
		}

		[[nodiscard]] constexpr T volume() const noexcept {
			const Vertex dimensions = maximums - minimums;
			return dimensions.x * dimensions.y * dimensions.z;
		}

#pragma endregion

		[[nodiscard]] constexpr T distance_squared_from(const Vertex& point) const noexcept {
			T distanceSquared = T(0);
			if (point.x < minimums.x)
				distanceSquared += Algorithms::Math::square(minimums.x - point.x);
			else if (point.x > maximums.x)
				distanceSquared += Algorithms::Math::square(point.x - maximums.x);
			if (point.y < minimums.y)
				distanceSquared += Algorithms::Math::square(minimums.y - point.y);
			else if (point.y > maximums.y)
				distanceSquared += Algorithms::Math::square(point.y - maximums.y);
			if (point.z < minimums.z)
				distanceSquared += Algorithms::Math::square(minimums.z - point.z);
			else if (point.z > maximums.z)
				distanceSquared += Algorithms::Math::square(point.z - maximums.z);

			return distanceSquared;
		}

		[[nodiscard]] constexpr T enlargement(const Self& other) const noexcept {
			return merged_with(other).volume() - volume();
		}

		[[nodiscard]] constexpr Self expanded(const T ratio) const noexcept {
			return Self { .minimums = minimums * ratio, .maximums = maximums * ratio };
		}

		[[nodiscard]] constexpr Self expanded_by(const T scalar) const noexcept {
			return Self {
				.minimums = { .x = minimums.x + scalar, .y = minimums.y + scalar, .z = minimums.z + scalar },
				.maximums = { .x = maximums.x + scalar, .y = minimums.y + scalar, .z = maximums.z + scalar },
			};
		}

		[[nodiscard]] constexpr Self expanded_by(const Self& other) const noexcept {
			return Self {
				.minimums = minimums - other.minimums,
				.maximums = maximums + other.maximums,
			};
		}

		[[nodiscard]] constexpr Self merged_with(const Self& other) const noexcept {
			return Self{ .minimums = minimums.minimum_between(other.minimums), .maximums = maximums.maximum_between(other.maximums) };
		}

#pragma endregion

	};

}