#pragma once

#include "Math.hpp"
#include "../../Structures/Miscellaneous/Vector2.hpp"

#include <iterator>

namespace Algorithms::Geometry {

	using DSA::Vector2;

#pragma region Area

	constexpr static double area_of_circle(const double radius) noexcept {
		return radius * radius * Constants::pi;
	}

	template <typename T, std::input_iterator ITERATOR>
	constexpr static double area_of_polygon_signed(ITERATOR begin, ITERATOR end) noexcept {
		if (begin == end)
			return 0;

		const Vector2<T> firstPoint = *begin;
		Vector2<T> previousPoint = firstPoint;
		double sum = 0;
		for (++begin; begin != end; ++begin) {
			const Vector2<T> point = *begin;
			sum += static_cast<double>(previousPoint.x) * point.y
			       - static_cast<double>(point.x) * previousPoint.y;
			previousPoint = point;
		}
		sum += static_cast<double>(previousPoint.x) * firstPoint.y
		       - static_cast<double>(firstPoint.x) * previousPoint.y;
		return sum / 2;
	}

	template <typename T>
	constexpr static T area_of_rectangle(const T width, const T length) noexcept {
		return width * length;
	}

	template <typename T>
	constexpr static T area_of_square(const T width) noexcept {
		return width * width;
	}

	template <typename T>
	constexpr static double area_of_triangle_signed(const Vector2<T> vertex1, const Vector2<T> vertex2, const Vector2<T> vertex3) noexcept {
		return ((static_cast<double>(vertex2.x) - vertex1.x) * (static_cast<double>(vertex3.y) - vertex1.y)
		        - (static_cast<double>(vertex2.y) - vertex1.y) * (static_cast<double>(vertex3.x) - vertex1.x)) / 2;
	}

	template <typename T>
	constexpr static double area_of_triangle(const T sideLength1, const T sideLength2, const T sideLength3) noexcept {
		const double a = sideLength1, b = sideLength2, c = sideLength3;
		const double s = (a + b + c) / 2;
		return Math::square_root(s * (s - a) * (s - b) * (s - c));
	}

#pragma endregion

#pragma region Perimeter

	constexpr static double circumference_of_circle(const double diameter) noexcept {
		return diameter * Constants::pi;
	}

	template <typename T, std::input_iterator ITERATOR>
	constexpr static double perimeter_of_polygon(ITERATOR begin, ITERATOR end) noexcept {
		if (begin == end)
			return 0;

		const Vector2<T> firstPoint = *begin;
		Vector2<T> previousPoint = firstPoint;
		double sum = 0;
		for (++begin; begin != end; ++begin) {
			const Vector2<T> point = *begin;
		sum += Math::hypotenuse(static_cast<double>(point.x) - previousPoint.x,
		                        static_cast<double>(point.y) - previousPoint.y);
			previousPoint = point;
		}
		sum += Math::hypotenuse(static_cast<double>(firstPoint.x) - previousPoint.x,
		                        static_cast<double>(firstPoint.y) - previousPoint.y);
		return sum;
	}

	template <typename T>
	constexpr static T perimeter_of_rectangle(const T width, const T length) noexcept {
		return (width + length) * 2;
	}

	template <typename T>
	constexpr static T perimeter_of_square(const T width) noexcept {
		return width * 4;
	}

	template <typename T>
	constexpr static T perimeter_of_triangle(const T sideLength1, const T sideLength2, const T sideLength3) noexcept {
		return sideLength1 + sideLength2 + sideLength3;
	}

#pragma endregion

#pragma region Lines

	template <typename T>
	constexpr static Vector2<T> get_u(
		const Vector2<T> a1, const Vector2<T> a2,
		const Vector2<T> b1, const Vector2<T> b2,
		const T denominator
	) noexcept {
		const T ua = ((b2.x - b1.x) * (a1.y - b1.y)
		              - (b2.y - b1.y) * (a1.x - b1.x)) / denominator;
		const T ub = ((a2.x - a1.x) * (a1.y - b1.y)
		              - (a2.y - a1.y) * (a1.x - b1.x)) / denominator;
		return Vector2<T>{ ua, ub };
	}

	template <typename T>
	constexpr static T lines_intersect(
		const Vector2<T> a1, const Vector2<T> a2,
		const Vector2<T> b1, const Vector2<T> b2
	) noexcept {
		return (b2.y - b1.y) * (a2.x - a1.x)
		       - (b2.x - b1.x) * (a2.y - a1.y);
	}

	template <typename T>
	constexpr static Vector2<T> lines_intersection(
		const Vector2<T> a1, const Vector2<T> a2,
		Vector2<T> b1, Vector2<T> b2,
		const T ua, const T ub
	) noexcept { //?
		return Vector2<T>{
			a1.x + ua * (a2.x - a1.x),
			a1.y + ub * (a2.y - a1.y)
		};
	}

	template <typename T>
	[[nodiscard]] constexpr static bool line_segments_intersect(const T ua, const T ub) noexcept {
		return ua >= 0 && ua <= 1 && ub >= 0 && ub <= 1;
	}

#pragma endregion

}
