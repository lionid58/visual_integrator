#pragma once
#include <string>
#include "iostream"
#include <vector>
#include "muParser.h"
#include "visual_integrator/mathcore/parser.h"

namespace visual_integrator {

// сохраняем выражение вида A (<, >, <=, >=) B как:
// A - B (<, >, <=, >=) 0
// A - B храниться в parsedCond
//условие в виде двух bool полей
struct Condition {
  ParserFunc parsedCond;
  //strict = true (< or >)
  //strict = false (<= or >=)
  bool strict = false;
  // мы не храним знак больше (>) или меньше (<)
  // мы просто в процессе обработки делаем выражение либo
  // A - B < 0
  // B - A < 0
};


class AreaParser {
 public:
  void ParseArea(const std::string& rawText);
  AreaParser() = default;
  ~AreaParser() = default;
  bool IsInside(double x, double y, double z);

 private:
  std::deque<Condition> conditions;
  void ProcessToken(const std::string& rawtoken);
};

}  // namespace visual_integrator