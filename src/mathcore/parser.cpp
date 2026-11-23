#include "visual_integrator/mathcore/parser.h"
namespace visual_integrator {

void ParserFunc::ParseFunc(const std::string& strFunc) { 
	try {
          parserF.SetExpr(strFunc);
	} 
	catch (mu::Parser::exception_type& e) {
          std::cout << e.GetMsg() << std::endl;
    }
}

ParserFunc::ParserFunc()
{
  parserF.DefineVar("x", &var_x);
  parserF.DefineVar("y", &var_y);
  parserF.DefineVar("z", &var_z);
}

double ParserFunc::Evaluate(double x, double y, double z) {
  var_x = x;
  var_y = y;
  var_z = z;
  try {return parserF.Eval();} 
  catch (mu::Parser::exception_type& e)
  { 
	  std::cout << e.GetMsg() << std::endl;
	  return 1e+300;
  }
}

}  // namespace visual_integrator