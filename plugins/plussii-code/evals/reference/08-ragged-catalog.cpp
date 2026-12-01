// A catalog of three keys of different lengths: how many keys, and how many entries each has.
#include <pluss/pluss.h>
#include <iostream>

int main() {
  using namespace pluss::kindle::literals;
  const auto catalog = pluss::kindle::Catalog({
      "north"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0, 4.0, 5.0})),
      "south"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0})),
      "east"_k = pluss::kindle::Stream(pluss::make_series({7.0, 8.0, 9.0})),
  });
  std::cout << "keys: " << catalog.nkeys() << "\n";
  for (const auto& key : catalog.keys()) std::cout << key << ": " << catalog.keys(key).size() << "\n";
}
