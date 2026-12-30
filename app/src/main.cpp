// bodycount - ReXGlue Recompiled Project

#include <rex/app/title_app.h>

#include "generated/default/bodycount_init.h"

class BodycountApp : public rex::app::TitleApp {
 public:
  BodycountApp() : TitleApp("bodycount", GetRecompiledModule()) {}
};

REX_TITLE_APP(BodycountApp)
