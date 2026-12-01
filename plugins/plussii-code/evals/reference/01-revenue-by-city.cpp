// Total revenue per city in the "sales" example data.
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <iostream>

int main() {
  using namespace pluss::table;
  const auto sales = pluss::loader::datastore("sales").frame();
  const auto by_city = sales.group().by({"city"}).agg({{"revenue_total", "revenue", DataFrame::GroupOp::Sum}});
  std::cout << by_city;
}
