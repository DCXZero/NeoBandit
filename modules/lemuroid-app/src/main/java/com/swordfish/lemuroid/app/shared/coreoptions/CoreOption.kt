package com.swordfish.lemuroid.app.shared.coreoptions

import com.swordfish.lemuroid.lib.core.CoreVariable
import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import com.swordfish.libretrodroid.Variable
import java.io.Serializable

data class CoreOption(
    val variable: CoreVariable,
    val name: String,
    val optionValues: List<String>,
    /** Lemuroid-S: the core's own default (cores list it first when telling their options). */
    val coreDefault: String? = optionValues.firstOrNull(),
) : Serializable {
    companion object {
        fun fromLibretroDroidVariable(variable: Variable): CoreOption {
            val (name, values) = NativeCoreOptions.parseDescription(variable.description!!)!!
            val coreVariable = CoreVariable(variable.key!!, variable.value!!)
            return CoreOption(coreVariable, name, values)
        }
    }
}
