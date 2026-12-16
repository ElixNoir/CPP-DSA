#pragma once

#include "../General/Container.hpp"
#include "Vector2.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace DSA {

	template <concepts::ContainerPolicy ContainerPolicy, typename T>
		requires std::is_arithmetic_v<T>
	class Polygon : public ContainerPolicy::template STRUCTURE<Vector2<T>> {
	public:

		using Base = ContainerPolicy::template STRUCTURE<Vector2<T>>;
		using typename Base::INDEX;

		using Vertex = Vector2<T>;

		using Base::Base;

#pragma region Methods

		[[nodiscard]] constexpr double distance_between(Vertex point, INDEX count) const noexcept {
			if (count == 0)
				return -std::numeric_limits<double>::infinity();

			const double x = point.x, y = point.y;

			bool inside = false;
			double minimumDistanceSquared = std::numeric_limits<double>::infinity();

			const Vertex* const data = Base::get_data();
			for (INDEX i = 0, j = count - 1; i < count; j = i++) {
				const double xi = data[i].x, yi = data[i].y;
				const double xj = data[j].x, yj = data[j].y;

				if (((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi) + xi))
					inside = !inside;

				const double dx = xi - xj, dy = yi - yj;
				const double lengthSquared = dx * dx + dy * dy;
				const double projection = lengthSquared == 0
					? 0
					: std::clamp(((x - xj) * dx + (y - yj) * dy) / lengthSquared, 0.0, 1.0);
				const double projX = xj + projection * dx;
				const double projY = yj + projection * dy;
				const double distanceX = x - projX, distanceY = y - projY;
				minimumDistanceSquared = std::min(minimumDistanceSquared, distanceX * distanceX + distanceY * distanceY);
			}

			const double distance = std::sqrt(minimumDistanceSquared);
			if (distance == 0)
				return 0;
			return inside ? distance : -distance;
		}

#pragma region Testing

		[[nodiscard]] static bool run_tests()
			requires (Base::is_dynamic && std::is_floating_point_v<T>)
		{
			const Vertex vertices[]{ Vertex{ 0, 0 }, Vertex{ 2, 0 }, Vertex{ 2, 2 }, Vertex{ 0, 2 } };
			Polygon polygon(vertices, 4);
			const double insideDistance = polygon.distance_between(Vertex{ 1, 1 }, 4);
			const double outsideDistance = polygon.distance_between(Vertex{ 3, 1 }, 4);
			const double edgeDistance = polygon.distance_between(Vertex{ 2, 1 }, 4);
			return insideDistance > 0 && outsideDistance < 0 && edgeDistance == 0
				&& std::isinf(polygon.distance_between(Vertex{ 1, 1 }, 0));
		}

#pragma endregion

#pragma endregion

	};

}